//
// AAD_A1 --- server + clients (Group 1, recommended): TCP connections, one line of text per message, the job as text
//
// SVA: plain TCP sockets (no libraries; Mac, Linux, Raspberry Pi)
// SVB: one line of text per message, ending in '\n' (readable, testable with nc, no byte-order problems between machines)
// SVC: the client receives the prepared job as text, so it needs neither the file nor the front-end code
//
// protocol:
//   client -> server   HELLO ENGINE LABEL MACHINE...           once, after connecting (MACHINE may contain spaces)
//   server -> client   JOB ...                                 the job (job_to_text), once
//   server -> client   RANGE FIRST COUNT                       search the counters FIRST .. FIRST+COUNT-1
//   client -> server   DONE FIRST COUNT SECONDS N HIT1 .. HITN  range finished in SECONDS, N hits (at most NET_MAX_HITS)
//   server -> client   STOP                                    a hit was found, checked and saved: the client exits
//
// requires: aad_search.h, <stdio.h>, <stdlib.h>, <string.h>, <unistd.h>
//

#ifndef AAD_NET
#define AAD_NET

#include <errno.h>
#include <stdarg.h>
#include <netdb.h>
#include <sys/socket.h>

#define NET_LINE_MAX     2048   // the longest line: a 4-chunk job, about 900 characters
#define NET_MAX_HITS       16   // hits reported per range
#define NET_DEFAULT_PORT "5555"


//
// connections
//

typedef struct
{
  int fd;                   // the socket
  int len;                  // bytes waiting in buf (part of a line, or several lines)
  char buf[NET_LINE_MAX];
}
net_conn_t;

// net_listen(): server socket on every IPv4 address of this machine; returns the socket, -1 on error
__attribute__((unused))
static int net_listen(const char *port)
{
  struct addrinfo hints,*res;
  int fd,one = 1;

  memset(&hints,0,sizeof(hints));
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  hints.ai_flags = AI_PASSIVE;
  if(getaddrinfo(NULL,port,&hints,&res) != 0)
  {
    fprintf(stderr,"net_listen: bad port \"%s\"\n",port);
    return -1;
  }
  fd = socket(res->ai_family,res->ai_socktype,res->ai_protocol);
  if(fd < 0 || setsockopt(fd,SOL_SOCKET,SO_REUSEADDR,&one,sizeof(one)) != 0 ||
     bind(fd,res->ai_addr,res->ai_addrlen) != 0 || listen(fd,16) != 0)
  {
    perror("net_listen");
    if(fd >= 0)
      close(fd);
    fd = -1;
  }
  freeaddrinfo(res);
  return fd;
}

// net_connect(): client socket connected to host:port (name or address, IPv4 or IPv6); returns the socket, -1 on error
__attribute__((unused))
static int net_connect(const char *host,const char *port)
{
  struct addrinfo hints,*res,*p;
  int fd = -1,err;

  memset(&hints,0,sizeof(hints));
  hints.ai_family = AF_UNSPEC;
  hints.ai_socktype = SOCK_STREAM;
  if((err = getaddrinfo(host,port,&hints,&res)) != 0)
  {
    fprintf(stderr,"net_connect(%s:%s): %s\n",host,port,gai_strerror(err));
    return -1;
  }
  for(p = res;p != NULL && fd < 0;p = p->ai_next)
  {
    fd = socket(p->ai_family,p->ai_socktype,p->ai_protocol);
    if(fd >= 0 && connect(fd,p->ai_addr,p->ai_addrlen) != 0)
    {
      close(fd);
      fd = -1;
    }
  }
  freeaddrinfo(res);
  if(fd < 0)
    fprintf(stderr,"net_connect(%s:%s): cannot connect\n",host,port);
  return fd;
}

// net_send(): send one line (printf-style; the caller writes the '\n'); returns 0, or -1 if the connection is gone
__attribute__((unused,format(printf,2,3)))
static int net_send(int fd,const char *format,...)
{
  char line[NET_LINE_MAX];
  va_list ap;

  va_start(ap,format);
  int n = vsnprintf(line,sizeof(line),format,ap);
  va_end(ap);
  if(n < 0 || n >= (int)sizeof(line))
    return -1;
  for(int done = 0;done < n;)
  {
    ssize_t w = write(fd,line + done,(size_t)(n - done));
    if(w < 0 && errno == EINTR)
      continue;
    if(w <= 0)
      return -1;
    done += (int)w;
  }
  return 0;
}

// net_take_line(): if buf holds a complete line, move it to line (without the '\n') and return 1; otherwise return 0
__attribute__((unused))
static int net_take_line(net_conn_t *c,char *line,size_t size)
{
  char *nl = (char *)memchr(c->buf,'\n',(size_t)c->len);
  if(nl == NULL)
    return 0;
  int n = (int)(nl - c->buf);
  snprintf(line,size,"%.*s",n,c->buf);
  c->len -= n + 1;
  memmove(c->buf,nl + 1,(size_t)c->len);
  return 1;
}

// net_fill(): ONE read() into buf (the server calls it when poll() says there is data, so it never blocks there);
// returns the number of bytes read, 0 if the other side closed the connection, -1 on error or on a line that is too long
__attribute__((unused))
static int net_fill(net_conn_t *c)
{
  if(c->len >= (int)sizeof(c->buf))
    return -1;
  ssize_t r;
  do
    r = read(c->fd,c->buf + c->len,sizeof(c->buf) - (size_t)c->len);
  while(r < 0 && errno == EINTR);
  if(r > 0)
    c->len += (int)r;
  return (r < 0) ? -1 : (int)r;
}

// net_read_line(): wait for the next line (client side); returns 1, or 0 if the connection was closed
__attribute__((unused))
static int net_read_line(net_conn_t *c,char *line,size_t size)
{
  while(net_take_line(c,line,size) == 0)
    if(net_fill(c) <= 0)
      return 0;
  return 1;
}


//
// the job as text (SVC)
//
//   JOB n_tail_chunks nonce_pos nonce_len radix zero_bits crc_pos crc_from crc_init  midstate[0..4]  tail[0..16*n-1]  nonce_base
//   numbers in decimal, crc_init / midstate / tail words as 8 hex digits, nonce_base as 2 hex digits per byte (no spaces)
//
// tail_file_offset and tail_file_size are not sent: only apply_counter() (on the server) uses them
// NC: the per-digit CRC tables (crc_fast, crc_const, crc_digit[]) are not sent either: the client rebuilds them from the
//     fields above with job_prepare_crc_digits(), the same function the front-ends use
//

__attribute__((unused))
static int job_to_text(const search_job_t *job,char *text,size_t size)
{
  size_t n = 0;
  int k;

#define NET_ADD(...) do { k = snprintf(text + n,size - n,__VA_ARGS__); if(k < 0 || (size_t)k >= size - n) return -1; n += (size_t)k; } while(0)
  NET_ADD("JOB %d %d %d %d %d %d %d %08x",job->n_tail_chunks,job->nonce_pos,job->nonce_len,job->radix,job->zero_bits,
          job->crc_pos,job->crc_from,job->crc_init);
  for(int i = 0;i < 5;i++)
    NET_ADD(" %08x",job->midstate[i]);
  for(int i = 0;i < 16 * job->n_tail_chunks;i++)
    NET_ADD(" %08x",job->tail[i]);
  NET_ADD(" ");
  for(int i = 0;i < job->nonce_len;i++)
    NET_ADD("%02x",job->nonce_base[i]);
#undef NET_ADD
  return 0;
}

static int net_hex_digit(char c)
{
  return (c >= '0' && c <= '9') ? c - '0' : (c >= 'a' && c <= 'f') ? c - 'a' + 10 : (c >= 'A' && c <= 'F') ? c - 'A' + 10 : -1;
}

// job_from_text(): the inverse; the text comes from the network, so every value is checked with the same limits as
// job_set_nonce() and job_enable_crc(); returns 0, or -1 for a bad line
__attribute__((unused))
static int job_from_text(const char *text,search_job_t *job)
{
  int k;
  unsigned int v;

  memset(job,0,sizeof(*job));
  if(sscanf(text,"JOB %d %d %d %d %d %d %d %x%n",&job->n_tail_chunks,&job->nonce_pos,&job->nonce_len,&job->radix,
            &job->zero_bits,&job->crc_pos,&job->crc_from,&v,&k) != 8)
    return -1;
  job->crc_init = v;
  text += k;
  int tail_bytes = 64 * job->n_tail_chunks;
  if(job->n_tail_chunks < 1 || job->n_tail_chunks > MAX_TAIL_CHUNKS ||
     job->nonce_len < 1 || job->nonce_len > MAX_NONCE_LEN || job->nonce_pos < 0 || job->nonce_pos + job->nonce_len > tail_bytes ||
     job->radix < 2 || job->radix > 256 || job->zero_bits < 1 || job->zero_bits > 32 ||
     (job->crc_pos >= 0 && (job->crc_pos + 4 > tail_bytes || job->crc_from < 0 || job->crc_from > job->crc_pos)))
    return -1;
  for(int i = 0;i < 5;i++,text += k)
    if(sscanf(text," %8x%n",&v,&k) != 1)
      return -1;
    else
      job->midstate[i] = v;
  for(int i = 0;i < 16 * job->n_tail_chunks;i++,text += k)
    if(sscanf(text," %8x%n",&v,&k) != 1)
      return -1;
    else
      job->tail[i] = v;
  if(*text++ != ' ')
    return -1;
  for(int i = 0;i < job->nonce_len;i++,text += 2)
  { // exactly 2 hex digits per byte (sscanf's %2x would also accept 1 digit at the end of a cut line)
    int hi = net_hex_digit(text[0]),lo = (hi < 0) ? -1 : net_hex_digit(text[1]);
    if(lo < 0 || 16 * hi + lo + job->radix - 1 > 255)
      return -1;
    job->nonce_base[i] = (u08_t)(16 * hi + lo);
  }
  return (*text == '\0') ? 0 : -1;
}

#endif
