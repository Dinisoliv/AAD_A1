//
// AAD_A1 --- step 3 test: midstate + tail must give the same SHA1 as the whole file
//
// compile: cc -march=native -Wall -Wextra -Wshadow -Werror -O3 test_midstate.c -o test_midstate
// usage:   ./test_midstate FILE... 2>/dev/null     (build_job() complains about every rejected position)
//
// for each file, every nonce position in the last 300 bytes is tried:
//   build_job() either accepts it (and then job_hash() must equal sha1_buffer()) or rejects it (tail too big)
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "aad_data_types.h"
#include "aad_sha1_cpu.h"
#include "aad_search.h"
#include "aad_file_core.h"

static int test_byte_helpers(void)
{
  u32_t tail[MAX_TAIL_CHUNKS * 16];
  memset(tail,0,sizeof(tail));
  for(int pos = 0;pos < 64 * MAX_TAIL_CHUNKS;pos++)
    tail_set_byte(tail,pos,(u32_t)(pos * 7 + 3));
  for(int pos = 0;pos < 64 * MAX_TAIL_CHUNKS;pos++)
    if(tail_get_byte(tail,pos) != ((u32_t)(pos * 7 + 3) & 0xFFu))
      return 0;
  tail[0] = 0;
  tail_set_byte(tail,0,0x12); tail_set_byte(tail,1,0x34); tail_set_byte(tail,2,0x56); tail_set_byte(tail,3,0x78);
  return tail[0] == 0x12345678u; // bytes 12 34 56 78 -> big-endian word 0x12345678
}

int main(int argc,char **argv)
{
  int failed = 0;

  printf("tail_set_byte/tail_get_byte: %s\n",test_byte_helpers() ? "ok" : "FAIL");
  for(int a = 1;a < argc;a++)
  {
    file_buf_t f;
    search_job_t job;
    u32_t full[5],fast[5];
    int accepted = 0,rejected = 0,bad = 0,min_chunks = MAX_TAIL_CHUNKS,max_chunks = 0;

    if(load_file(argv[a],&f) != 0)
    {
      failed = 1;
      continue;
    }
    sha1_buffer(f.data,f.size,full);
    for(long off = (f.size > 300) ? f.size - 300 : 0;off < f.size;off++)
    {
      if(build_job(&f,off,&job) != 0)
      {
        rejected++;
        continue;
      }
      accepted++;
      if(job.n_tail_chunks < min_chunks) min_chunks = job.n_tail_chunks;
      if(job.n_tail_chunks > max_chunks) max_chunks = job.n_tail_chunks;
      job_hash(&job,job.tail,fast);
      if(memcmp(full,fast,sizeof(full)) != 0)
        bad++;
    }
    printf("%s: %d nonce positions ok, %d wrong, %d rejected (too far from the end); tail %d..%d chunks\n",
           argv[a],accepted - bad,bad,rejected,min_chunks,max_chunks);
    if(bad != 0 || accepted == 0)
      failed = 1;
    free(f.data);
  }
  printf(failed ? "FAILED\n" : "ALL OK\n");
  return failed;
}
