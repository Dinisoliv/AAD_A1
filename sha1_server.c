//
// AAD_A1 --- server + clients (Group 1, recommended): the server
//
// loads FILE with the same front-ends as sha1_search, sends the job as text to every client (SVC) and hands out
// counter ranges; any number of clients (sha1_client), on any machine, with any engine
//
//   SVD: each range is sized from the client's measured speed to take about -t seconds (default 10); the first range of
//        a client (FIRST_RANGE counters) only measures that speed
//   SVE: a range goes to the "redo" list when its client disconnects or does not answer in TIMEOUT_FACTOR x the expected
//        time; redo ranges are handed out (cut to the size of the receiving client) before new counters
//   SVF: the first hit is checked with a full SHA1 of the modified file (not trusting the client), saved, and every
//        client gets STOP; a bad hit is reported and ignored
//   SVG: one thread, poll() on the listening socket and on every client
//   SVH: attempts/min per client and in total, on the screen and (-c) in the same CSV format as sha1_search -B:
//        one line per client (its label, machine and engine, seconds = time spent searching) and one total line
//        (engine "net", seconds = wall time since the first range was sent)
//
// usage: ./sha1_server [-p PORT] [-z BITS] [-s START] [-t SECONDS] [-o OUT] [-c CSV] [-m LABEL] FILE
//        Ctrl-C stops the clients and prints/writes the measurements without a hit
//

#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <poll.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "aad_data_types.h"
#include "aad_sha1_cpu.h"
#include "aad_search.h"
#include "aad_file_core.h"
#include "aad_formats.h"
#include "aad_engines.h"
#include "aad_bench.h"
#include "aad_net.h"

#define MAX_CLIENTS      64          // connected at the same time
#define MAX_STATS       256          // clients seen during one run (the ones that left keep their measurements)
#define MAX_REDO       1024          // ranges waiting to be searched again
#define FIRST_RANGE    (1ull << 24)  // SVD: first range of a client, to measure its speed (~2 s for one scalar core)
#define MIN_RANGE      (1ull << 20)
#define TIMEOUT_FACTOR 5.0           // SVE
#define PROGRESS_SECONDS 10.0

typedef struct
{
  char engine[32],label[64],machine[192];
  u64_t attempts;  // counters searched (finished ranges only)
  double busy;     // seconds spent on them, as measured by the client
  int hits;        // checked hits
}
stats_t;

typedef struct
{
  net_conn_t c;
  int active;          // this slot is in use
  int stats;           // index in stats[], -1 until HELLO
  u64_t first,count;   // the range being searched (count == 0: none)
  double sent_at;      // when it was sent
  double rate;         // attempts/s on the last range (0: not measured yet)
}
client_t;

static client_t clients[MAX_CLIENTS];
static stats_t stats[MAX_STATS];
static int n_stats = 0;
static struct { u64_t first,count; } redo[MAX_REDO];
static int n_redo = 0;
static u64_t next_counter = 0;
static double target_seconds = 10.0,t_start = -1.0;
static volatile sig_atomic_t interrupted = 0;

static void on_sigint(int sig)
{
  (void)sig;
  interrupted = 1;
}

// same as in sha1_search.c: NAME.ext -> NAME_final.ext
static void default_output_name(const char *in,char *out,size_t size)
{
  const char *dot = strrchr(in,'.');
  const char *slash = strrchr(in,'/');
  if(dot == NULL || (slash != NULL && dot < slash))
    snprintf(out,size,"%s_final",in);
  else
    snprintf(out,size,"%.*s_final%s",(int)(dot - in),in,dot);
}

static void usage(const char *program)
{
  fprintf(stderr,"usage: %s [-p PORT] [-z BITS] [-s START] [-t SECONDS] [-o OUT] [-c CSV] [-m LABEL] FILE\n",program);
  exit(1);
}

static const char *client_name(const client_t *cl)
{
  return (cl->stats >= 0) ? stats[cl->stats].label : "?";
}

// SVE: a range that must be searched again
static void put_back(u64_t first,u64_t count)
{
  if(count == 0)
    return;
  if(n_redo == MAX_REDO)
  {
    fprintf(stderr,"redo list full: counters %llu + %llu are skipped\n",(unsigned long long)first,(unsigned long long)count);
    return;
  }
  redo[n_redo].first = first;
  redo[n_redo].count = count;
  n_redo++;
}

static void drop_client(client_t *cl,const char *why)
{
  printf("client %d (%s) %s",(int)(cl - clients),client_name(cl),why);
  if(cl->count > 0)
    printf(": counters %llu + %llu will be searched again",(unsigned long long)cl->first,(unsigned long long)cl->count);
  printf("\n");
  fflush(stdout);
  put_back(cl->first,cl->count);
  cl->count = 0;
  close(cl->c.fd);
  cl->active = 0;
}

// SVD: about target_seconds of work for this client, redo ranges first; returns 0, or -1 if the client is gone
static int give_range(client_t *cl,double now)
{
  u64_t want = (cl->rate > 0.0) ? (u64_t)(cl->rate * target_seconds) : FIRST_RANGE;
  if(want < MIN_RANGE)
    want = MIN_RANGE;
  if(n_redo > 0)
  {
    cl->first = redo[n_redo - 1].first;
    cl->count = (redo[n_redo - 1].count < want) ? redo[n_redo - 1].count : want;
    redo[n_redo - 1].first += cl->count;
    redo[n_redo - 1].count -= cl->count;
    if(redo[n_redo - 1].count == 0)
      n_redo--;
  }
  else
  {
    cl->first = next_counter;
    cl->count = want;
    next_counter += want;
  }
  cl->sent_at = now;
  if(t_start < 0.0)
    t_start = now;
  return net_send(cl->c.fd,"RANGE %llu %llu\n",(unsigned long long)cl->first,(unsigned long long)cl->count);
}

// one line from a client; returns 1 if it reported a good hit (checked and saved), -1 if the hit could not be saved
static int handle_line(client_t *cl,const char *line,search_job_t *job,file_buf_t *f,const char *job_text,
                       const char *out_name,double now)
{
  if(cl->stats < 0)
  { // the first line must be HELLO ENGINE LABEL MACHINE...
    char engine[32],label[64],machine[192];
    if(sscanf(line,"HELLO %31s %63s %191[^\n]",engine,label,machine) != 3 || n_stats == MAX_STATS)
    {
      drop_client(cl,"sent a bad HELLO");
      return 0;
    }
    cl->stats = n_stats++;
    memset(&stats[cl->stats],0,sizeof(stats_t));
    snprintf(stats[cl->stats].engine,sizeof(stats[cl->stats].engine),"%s",engine);
    snprintf(stats[cl->stats].label,sizeof(stats[cl->stats].label),"%s",label);
    snprintf(stats[cl->stats].machine,sizeof(stats[cl->stats].machine),"%s",machine);
    printf("client %d: %s, engine %s, %s\n",(int)(cl - clients),label,engine,machine);
    fflush(stdout);
    if(net_send(cl->c.fd,"%s\n",job_text) != 0 || give_range(cl,now) != 0)
      drop_client(cl,"disconnected");
    return 0;
  }
  unsigned long long first,count;
  double seconds;
  int n,k;
  if(sscanf(line,"DONE %llu %llu %lf %d%n",&first,&count,&seconds,&n,&k) != 4 || cl->count == 0 || first != cl->first ||
     count > cl->count || seconds < 0.0 || n < 0 || n > NET_MAX_HITS)
  {
    drop_client(cl,"sent an unexpected line");
    return 0;
  }
  stats_t *s = &stats[cl->stats];
  s->attempts += count;
  s->busy += seconds;
  if(count > 0 && seconds > 0.0)
    cl->rate = (double)count / seconds;
  put_back(first + count,cl->count - count); // the client stopped early (a hit): the rest is searched again if it is bad
  cl->count = 0;
  const char *p = line + k;
  for(int i = 0;i < n;i++)
  {
    unsigned long long h;
    int m;
    u32_t hash[5];
    char hex[41];
    if(sscanf(p," %llu%n",&h,&m) != 1)
    {
      drop_client(cl,"sent a bad hit list");
      return 0;
    }
    p += m;
    if(h < first || h >= first + count)
    {
      printf("client %s: hit %llu is outside its range, ignored\n",client_name(cl),h);
      continue;
    }
    // SVF: independent check, full SHA1 of the whole modified file
    apply_counter(job,(u64_t)h,f);
    sha1_buffer(f->data,f->size,hash);
    sha1_to_hex(hash,hex);
    if((hash[4] & hit_mask(job->zero_bits)) != 0u)
    {
      printf("client %s (engine %s): counter %llu is NOT a hit (SHA1 %s), ignored\n",client_name(cl),s->engine,h,hex);
      continue;
    }
    s->hits++;
    printf("hit from client %d (%s, engine %s): counter %llu\n",(int)(cl - clients),client_name(cl),s->engine,h);
    if(save_file(out_name,f) != 0)
      return -1;
    printf("%s  %s\n",hex,out_name);
    return 1;
  }
  if(give_range(cl,now) != 0)
    drop_client(cl,"disconnected");
  return 0;
}

// SVH
static void report(const char *file_name,const search_job_t *job,const char *label,const char *csv_name,int found)
{
  double wall = (t_start < 0.0) ? 0.0 : now_seconds() - t_start;
  u64_t total = 0;
  char date[32];
  time_t now = time(NULL);
  FILE *fp = NULL;

  strftime(date,sizeof(date),"%Y-%m-%d %H:%M",localtime(&now));
  if(csv_name != NULL && (fp = fopen(csv_name,"a")) == NULL)
    fprintf(stderr,"cannot write \"%s\" (does its folder exist?)\n",csv_name);
  if(fp != NULL && ftell(fp) == 0) // new file: the same header as sha1_search -B
    fprintf(fp,"date,label,machine,engine,file,tail_chunks,zero_bits,seconds,attempts,attempts_per_min,hits,energy_J,attempts_per_J\n");
  printf("\nper client (attempts/min while searching):\n");
  for(int i = 0;i < n_stats;i++)
  {
    const stats_t *s = &stats[i];
    double per_min = (s->busy > 0.0) ? 60.0 * (double)s->attempts / s->busy : 0.0;
    total += s->attempts;
    printf("  %-14s %-10s %.4g attempts in %.1f s: %.4g attempts/min  (%s)\n",s->label,s->engine,(double)s->attempts,
           s->busy,per_min,s->machine);
    if(fp != NULL)
      fprintf(fp,"%s,%s,\"%s\",%s,%s,%d,%d,%.3f,%llu,%.0f,%d,NA,NA\n",date,s->label,s->machine,s->engine,file_name,
              job->n_tail_chunks,job->zero_bits,s->busy,(unsigned long long)s->attempts,per_min,s->hits);
  }
  double per_min = (wall > 0.0) ? 60.0 * (double)total / wall : 0.0;
  printf("total: %.4g attempts in %.1f s with %d client%s: %.4g attempts/min\n",(double)total,wall,n_stats,
         (n_stats == 1) ? "" : "s",per_min);
  if(fp != NULL)
  {
    fprintf(fp,"%s,%s,\"%d clients\",net,%s,%d,%d,%.3f,%llu,%.0f,%d,NA,NA\n",date,label,n_stats,file_name,
            job->n_tail_chunks,job->zero_bits,wall,(unsigned long long)total,per_min,found);
    fclose(fp);
  }
}

// the IPv4 addresses of this machine, so the clients know what to connect to
static void print_addresses(const char *port)
{
  struct ifaddrs *list,*a;
  char ip[INET_ADDRSTRLEN];

  if(getifaddrs(&list) != 0)
    return;
  for(a = list;a != NULL;a = a->ifa_next)
    if(a->ifa_addr != NULL && a->ifa_addr->sa_family == AF_INET &&
       inet_ntop(AF_INET,&((struct sockaddr_in *)(void *)a->ifa_addr)->sin_addr,ip,sizeof(ip)) != NULL)
      printf("  ./sha1_client -e ENGINE %s %s\n",ip,port);
  freeifaddrs(list);
}

int main(int argc,char **argv)
{
  const char *port = NET_DEFAULT_PORT,*out_name = NULL,*csv_name = NULL,*label = "net";
  char out_buffer[1024],line[NET_LINE_MAX],job_text[NET_LINE_MAX];
  int zero_bits = 32,opt,found = 0;
  file_buf_t f;
  static search_job_t job;
  struct pollfd fds[MAX_CLIENTS + 1];
  int who[MAX_CLIENTS + 1];
  struct sigaction sa;

  while((opt = getopt(argc,argv,"p:z:s:t:o:c:m:")) != -1)
    switch(opt)
    {
      case 'p': port = optarg; break;
      case 'z': zero_bits = atoi(optarg); break;
      case 's': next_counter = strtoull(optarg,NULL,0); break;
      case 't': target_seconds = atof(optarg); break;
      case 'o': out_name = optarg; break;
      case 'c': csv_name = optarg; break;
      case 'm': label = optarg; break;
      default:  usage(argv[0]);
    }
  if(optind != argc - 1 || target_seconds <= 0.0)
    usage(argv[0]);
  const char *in_name = argv[optind];
  if(out_name == NULL)
  {
    default_output_name(in_name,out_buffer,sizeof(out_buffer));
    out_name = out_buffer;
  }
  if(prepare_file(in_name,zero_bits,&f,&job) != 0)
    return 1;
  if(job_to_text(&job,job_text,sizeof(job_text)) != 0)
  {
    fprintf(stderr,"the job does not fit in one line\n");
    return 1;
  }
  int lfd = net_listen(port);
  if(lfd < 0)
    return 1;
  signal(SIGPIPE,SIG_IGN); // a client that disappears gives a write error, not the end of the server
  memset(&sa,0,sizeof(sa));
  sa.sa_handler = on_sigint; // no SA_RESTART: Ctrl-C interrupts poll()
  sigemptyset(&sa.sa_mask);
  sigaction(SIGINT,&sa,NULL);
  printf("%s: %d nonce bytes, radix %d, %d tail chunk%s per attempt; %d zero bits, start %llu, ~%.0f s per range\n",
         in_name,job.nonce_len,job.radix,job.n_tail_chunks,(job.n_tail_chunks == 1) ? "" : "s",zero_bits,
         (unsigned long long)next_counter,target_seconds);
  printf("waiting for clients on port %s:\n",port);
  print_addresses(port);
  fflush(stdout);

  double next_report = now_seconds() + PROGRESS_SECONDS;
  while(!interrupted && found == 0)
  {
    int n = 0;
    fds[n].fd = lfd;
    fds[n].events = POLLIN;
    who[n++] = -1;
    for(int i = 0;i < MAX_CLIENTS;i++)
      if(clients[i].active)
      {
        fds[n].fd = clients[i].c.fd;
        fds[n].events = POLLIN;
        who[n++] = i;
      }
    if(poll(fds,(nfds_t)n,1000) < 0)
    {
      if(errno == EINTR)
        continue;
      perror("poll");
      break;
    }
    double now = now_seconds();
    for(int j = 0;j < n && found == 0;j++)
    {
      if((fds[j].revents & (POLLIN | POLLHUP | POLLERR)) == 0)
        continue;
      if(who[j] < 0)
      { // a new client
        int fd = accept(lfd,NULL,NULL),i;
        if(fd < 0)
          continue;
        for(i = 0;i < MAX_CLIENTS && clients[i].active;i++)
          ;
        if(i == MAX_CLIENTS)
        {
          fprintf(stderr,"too many clients, connection refused\n");
          close(fd);
          continue;
        }
        memset(&clients[i],0,sizeof(client_t));
        clients[i].c.fd = fd;
        clients[i].active = 1;
        clients[i].stats = -1;
        continue;
      }
      client_t *cl = &clients[who[j]];
      if(net_fill(&cl->c) <= 0)
      {
        drop_client(cl,"disconnected");
        continue;
      }
      while(cl->active && found == 0 && net_take_line(&cl->c,line,sizeof(line)))
        found = handle_line(cl,line,&job,&f,job_text,out_name,now);
    }
    // SVE: clients that take far longer than expected lose their range
    for(int i = 0;i < MAX_CLIENTS && found == 0;i++)
    {
      client_t *cl = &clients[i];
      if(!cl->active || cl->count == 0)
        continue;
      double expected = (cl->rate > 0.0) ? (double)cl->count / cl->rate : target_seconds;
      if(expected < target_seconds)
        expected = target_seconds;
      if(now - cl->sent_at > TIMEOUT_FACTOR * expected)
        drop_client(cl,"did not answer in time");
    }
    if(t_start >= 0.0 && now >= next_report)
    {
      u64_t total = 0;
      int connected = 0;
      for(int i = 0;i < n_stats;i++)
        total += stats[i].attempts;
      for(int i = 0;i < MAX_CLIENTS;i++)
        connected += clients[i].active;
      printf("  %.3g attempts in %.0f s (%.4g attempts/min), %d client%s connected\n",(double)total,now - t_start,
             60.0 * (double)total / (now - t_start),connected,(connected == 1) ? "" : "s");
      fflush(stdout);
      next_report += PROGRESS_SECONDS;
    }
  }
  for(int i = 0;i < MAX_CLIENTS;i++)
    if(clients[i].active)
    {
      (void)net_send(clients[i].c.fd,"STOP\n");
      close(clients[i].c.fd);
      clients[i].active = 0;
    }
  close(lfd);
  if(found == 0)
    printf("stopped without a hit\n");
  report(in_name,&job,label,csv_name,found == 1);
  free(f.data);
  return (found == 1) ? 0 : 1;
}
