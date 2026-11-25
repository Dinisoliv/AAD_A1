//
// AAD_A1 --- server + clients (Group 1): the client
//
// connects to sha1_server, receives the job as text (SVC), then searches every range the server sends with any engine
// of aad_engines.h and reports the time it took and the hits; it stops a range early when it finds a hit (SVF: the
// server stops at the first checked hit, so there is no reason to finish the range)
// SVI: between engine batches it checks (without waiting) whether a STOP has arrived, so after another client's hit it
//      stops within one batch instead of at the end of its range; SVJ: the abandoned range is not reported
//
// usage: ./sha1_client [-e ENGINE] [-m LABEL] HOST [PORT]      (the server prints the addresses to use)
//
// requires: aad_net.h (protocol), aad_engines.h, aad_bench.h (now_seconds, machine_name)
//

#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <poll.h>
#include "aad_data_types.h"
#include "aad_sha1_cpu.h"
#include "aad_search.h"
#include "aad_file_core.h" // job_prepare_crc_digits() (NC)
#include "aad_engines.h"
#include "aad_bench.h"
#include "aad_net.h"

static void usage(const char *program)
{
  fprintf(stderr,"usage: %s [-e ENGINE] [-m LABEL] HOST [PORT]   (default port %s; LABEL without spaces)\n",program,NET_DEFAULT_PORT);
  exit(1);
}

// SVI: returns 1 if, without waiting, the server has sent STOP or closed the connection; 0 if nothing has arrived
// (during a range the server sends nothing else, so any other line is a protocol error and also ends the client)
static int stop_waiting(net_conn_t *c,char *line,size_t size)
{
  struct pollfd p = { c->fd,POLLIN,0 };

  if(poll(&p,1,0) <= 0)
    return 0;
  if(net_fill(c) <= 0)
    return 1;
  if(net_take_line(c,line,size) == 0)
    return 0; // only part of a line so far
  if(strcmp(line,"STOP") != 0)
    fprintf(stderr,"unexpected line from the server during a range: %.60s\n",line);
  return 1;
}

int main(int argc,char **argv)
{
  const char *engine_name = "scalar",*label = "-",*port = NET_DEFAULT_PORT;
  char line[NET_LINE_MAX],machine[192];
  static search_job_t job;
  int have_job = 0,opt;
  net_conn_t c;

  while((opt = getopt(argc,argv,"e:m:")) != -1)
    switch(opt)
    {
      case 'e': engine_name = optarg; break;
      case 'm': label = optarg; break;
      default:  usage(argv[0]);
    }
  if(optind != argc - 1 && optind != argc - 2)
    usage(argv[0]);
  if(label[0] == '\0' || strpbrk(label," \t\n") != NULL)
    usage(argv[0]);
  const char *host = argv[optind];
  if(optind + 1 < argc)
    port = argv[optind + 1];
  const engine_info_t *e = find_engine(engine_name);
  if(e == NULL)
    return 1;
  signal(SIGPIPE,SIG_IGN); // a server that disappears gives a write error, not a silent exit
  machine_name(machine,sizeof(machine));
  c.len = 0;
  if((c.fd = net_connect(host,port)) < 0)
    return 1;
  if(net_send(c.fd,"HELLO %s %s %s\n",e->name,label,machine) != 0)
  {
    fprintf(stderr,"cannot talk to the server\n");
    return 1;
  }
  printf("connected to %s:%s as %s (%s), engine %s\n",host,port,machine,label,e->name);
  fflush(stdout);
  while(net_read_line(&c,line,sizeof(line)))
  {
    unsigned long long first,count;
    if(strncmp(line,"JOB ",4) == 0)
    {
      if(job_from_text(line,&job) != 0)
      {
        fprintf(stderr,"bad JOB line from the server\n");
        break;
      }
      job_prepare_crc_digits(&job); // NC: the per-digit CRC tables are rebuilt here, not sent
      have_job = 1;
      printf("job: %d nonce bytes, radix %d, %d tail chunk%s per attempt, %d zero bits%s\n",job.nonce_len,job.radix,
             job.n_tail_chunks,(job.n_tail_chunks == 1) ? "" : "s",job.zero_bits,
             (job.crc_pos < 0) ? "" : job.crc_fast ? ", CRC (per-digit tables)" : ", CRC (byte by byte)");
    }
    else if(have_job && sscanf(line,"RANGE %llu %llu",&first,&count) == 2)
    {
      u64_t hits[NET_MAX_HITS],done = 0;
      int n = 0;
      double t0 = now_seconds();
      while(done < count && n == 0)
      { // engine-sized pieces; stop after the first piece with a hit
        u64_t step = (count - done < e->batch) ? count - done : e->batch;
        n = e->fn(&job,(u64_t)first + done,step,hits,NET_MAX_HITS);
        done += step;
        if(n == 0 && done < count && stop_waiting(&c,line,sizeof(line)))
        { // SVI/SVJ: another client's hit (or the server is gone): leave the range, report nothing
          printf("range %llu + %llu: stopped by the server after %llu counters (%.2f s)\n",first,count,
                 (unsigned long long)done,now_seconds() - t0);
          close(c.fd);
          return 0;
        }
      }
      double dt = now_seconds() - t0;
      if(n > NET_MAX_HITS)
        n = NET_MAX_HITS; // the engine counted more hits than it stored
      char done_line[64 + 21 * NET_MAX_HITS];
      int len = snprintf(done_line,sizeof(done_line),"DONE %llu %llu %.6f %d",first,(unsigned long long)done,dt,n);
      for(int i = 0;i < n;i++)
        len += snprintf(done_line + len,sizeof(done_line) - (size_t)len," %llu",(unsigned long long)hits[i]);
      if(net_send(c.fd,"%s\n",done_line) != 0)
        break;
      printf("range %llu + %llu: %.2f s, %.4g attempts/min%s\n",first,(unsigned long long)done,dt,
             (dt > 0.0) ? 60.0 * (double)done / dt : 0.0,(n > 0) ? ", HIT reported" : "");
      fflush(stdout);
    }
    else if(strcmp(line,"STOP") == 0)
    {
      printf("the server stopped the search (a hit was found, or the server was stopped by hand)\n");
      close(c.fd);
      return 0;
    }
    else
    {
      fprintf(stderr,"unexpected line from the server: %.60s\n",line);
      break;
    }
  }
  printf("connection to the server closed\n");
  close(c.fd);
  return 1;
}
