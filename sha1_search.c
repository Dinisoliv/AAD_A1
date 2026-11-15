//
// AAD_A1 --- search program: change FILE so that its SHA1 ends with zero bits
//
// compile: cc -march=native -Wall -Wextra -Wshadow -Werror -O3 sha1_search.c -o sha1_search
// usage:   ./sha1_search [-e ENGINE] [-z BITS] [-s START] [-o OUT] FILE
//            -e ENGINE  engine from aad_engines.h (default: scalar)
//            -z BITS    trailing zero bits wanted (default: 32; use e.g. 24 for a 1-second test)
//            -s START   first counter (default: 0); give different machines different starts to split the work
//            -o OUT     output file (default: FILE with "_final" before the extension)
// example: ./sha1_search -z 24 examples/example_frame_001.ppm && sha1sum examples/example_frame_001_final.ppm
//

#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "aad_data_types.h"
#include "aad_sha1_cpu.h"
#include "aad_search.h"
#include "aad_file_core.h"
#include "aad_formats.h"
#include "aad_engines.h"

#define PROGRESS_SECONDS 10.0

static double now_seconds(void)
{
  struct timespec t;
  (void)clock_gettime(CLOCK_MONOTONIC,&t);
  return (double)t.tv_sec + 1.0e-9 * (double)t.tv_nsec;
}

// "dir/name.ext" -> "dir/name_final.ext"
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
  fprintf(stderr,"usage: %s [-e ENGINE] [-z BITS] [-s START] [-o OUT] FILE\n",program);
  exit(1);
}

int main(int argc,char **argv)
{
  const char *engine_name = "scalar",*out_name = NULL;
  char out_buffer[1024],hex[41];
  int zero_bits = 32,opt;
  u64_t first = 0;
  file_buf_t f;
  static search_job_t job; // static: the job is ~ 500 bytes, no need to keep it on the stack

  // 1. options
  while((opt = getopt(argc,argv,"e:z:s:o:")) != -1)
    switch(opt)
    {
      case 'e': engine_name = optarg; break;
      case 'z': zero_bits = atoi(optarg); break;
      case 's': first = strtoull(optarg,NULL,0); break;
      case 'o': out_name = optarg; break;
      default:  usage(argv[0]);
    }
  if(optind != argc - 1)
    usage(argv[0]);
  const char *in_name = argv[optind];
  if(out_name == NULL)
  {
    default_output_name(in_name,out_buffer,sizeof(out_buffer));
    out_name = out_buffer;
  }
  const engine_info_t *e = find_engine(engine_name);
  if(e == NULL)
    return 1;

  // 2. load the file and build the job (front-end chosen by the file extension)
  if(prepare_file(in_name,zero_bits,&f,&job) != 0)
    return 1;
  printf("%s: %d nonce bytes, radix %d, %d tail chunk%s per attempt; engine %s, %d zero bits, start %llu\n",
         in_name,job.nonce_len,job.radix,job.n_tail_chunks,(job.n_tail_chunks == 1) ? "" : "s",
         e->name,zero_bits,(unsigned long long)first);
  fflush(stdout);

  // 3. search, one batch at a time
  double t0 = now_seconds(),next_report = t0 + PROGRESS_SECONDS;
  u64_t counter = first,hits[16];
  for(;;)
  {
    int n = e->fn(&job,counter,e->batch,hits,16);
    if(n > 0)
    { // 4. a hit: the hits are in increasing order, take the first one
      u32_t hash[5];
      double dt = now_seconds() - t0;
      u64_t attempts = hits[0] - first + 1;
      apply_counter(&job,hits[0],&f);
      // independent check: full SHA1 of the whole modified file, NOT using the midstate or the engine
      sha1_buffer(f.data,f.size,hash);
      sha1_to_hex(hash,hex);
      if((hash[4] & hit_mask(zero_bits)) != 0u)
      {
        fprintf(stderr,"BUG: engine %s reported counter %llu, but the file's SHA1 is %s\n",e->name,(unsigned long long)hits[0],hex);
        return 1;
      }
      if(save_file(out_name,&f) != 0)
        return 1;
      printf("hit: counter %llu after %llu attempts in %.1f s (%.4g attempts/min)\n",(unsigned long long)hits[0],
             (unsigned long long)attempts,dt,60.0 * (double)attempts / dt);
      printf("%s  %s\n",hex,out_name);
      free(f.data);
      return 0;
    }
    counter += e->batch;
    if(counter < first)
    {
      fprintf(stderr,"the counter wrapped around without a hit\n");
      return 1;
    }
    // progress report
    double t = now_seconds();
    if(t >= next_report)
    {
      printf("  %.3g attempts in %.0f s (%.4g attempts/min)\n",(double)(counter - first),t - t0,60.0 * (double)(counter - first) / (t - t0));
      fflush(stdout);
      next_report += PROGRESS_SECONDS;
    }
  }
}
