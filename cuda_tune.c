//
// AAD_A1 --- CUDA engine, step 4: tuning sweep
//
// measures attempts/min of search_cuda() (the real engine, aad_engine_cuda.h) for every combination of
//   per_thread: counters searched by one GPU thread (more = fewer write_nonce() divisions and fewer threads to
//               start, fewer = more threads to hide latency and a smaller tail of idle threads in the last block)
//   batch:      counters per search_cuda() call = per kernel launch (bigger = launch/copy/sync overhead paid
//               less often, smaller = the caller checks the clock and prints progress more often)
// before the sweep: the generic kernel against the fast kernel of step 5 (when the file allows it)
// then prints the fastest one: put it in aad_engine_cuda.h (CUDA_PER_THREAD, CUDA_BATCH)
//
// usage: ./cuda_tune [FILE] [SECONDS] [CSV|-] [quick]   (defaults: examples/example_frame_001.ppm, 3 s, no CSV)
//          CSV    the whole table also goes to this file ("-" = no file)
//          quick  only one line: block size, registers, occupancy, generic vs fast kernel (no sweep); used by
//                 make cuda_blocks, which rebuilds the kernel for several block sizes and register limits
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
#include "aad_engine_cuda.h"

// the first sweep (1..4096 x 2^24..2^34) showed: below 64 per thread clearly slower, batches from 2^28 up within 1%
static const u32_t per_thread_list[] = { 64u,128u,256u,512u,1024u,2048u,4096u };
static const int batch_log2_list[] = { 28,30,32,34 };
#define N_PT ((int)(sizeof(per_thread_list) / sizeof(per_thread_list[0])))
#define N_B  ((int)(sizeof(batch_log2_list) / sizeof(batch_log2_list[0])))

static double now_seconds(void)
{
  struct timespec t;
  (void)clock_gettime(CLOCK_MONOTONIC,&t);
  return (double)t.tv_sec + 1.0e-9 * (double)t.tv_nsec;
}

// search_cuda() on consecutive batches until `seconds` have passed (at least 2 calls), returns attempts/min
static double measure(const search_job_t *job,u64_t batch,double seconds,u64_t *counter)
{
  static u64_t hits[CUDA_MAX_HITS];
  u64_t attempts = 0;
  int calls = 0;
  double t0,t;

  (void)search_cuda(job,*counter,batch,hits,CUDA_MAX_HITS); // warm-up of this combination, not counted
  *counter += batch;
  t0 = now_seconds();
  do
  {
    (void)search_cuda(job,*counter,batch,hits,CUDA_MAX_HITS);
    *counter += batch;
    attempts += batch;
    calls++;
    t = now_seconds();
  }
  while(t - t0 < seconds || calls < 2);
  return 60.0 * (double)attempts / (t - t0);
}

int main(int argc,char **argv)
{
  const char *file_name = (argc > 1) ? argv[1] : "examples/example_frame_001.ppm";
  double seconds = (argc > 2) ? atof(argv[2]) : 3.0;
  const char *csv_name = (argc > 3 && argv[3][0] != '\0' && strcmp(argv[3],"-") != 0) ? argv[3] : NULL;
  int quick = (argc > 4 && strcmp(argv[4],"quick") == 0);
  static search_job_t job;
  static double table[N_PT][N_B];
  file_buf_t f;
  u64_t counter = 0u;
  int best_p = 0,best_b = 0;
  FILE *csv = NULL;

  if(seconds <= 0.0)
    seconds = 3.0;
  if(prepare_file(file_name,32,&f,&job) != 0)
    return 1;
  if(csv_name != NULL && (csv = fopen(csv_name,"w")) == NULL)
  {
    fprintf(stderr,"cannot write \"%s\"\n",csv_name);
    return 1;
  }
  if(csv != NULL)
    fprintf(csv,"file,tail_chunks,per_thread,batch_log2,attempts_per_min\n");
  if(!quick)
  {
    printf("cuda_tune: %s (%d tail chunk%s), 32 zero bits, %.1f s per combination, block size %d\n",file_name,
           job.n_tail_chunks,(job.n_tail_chunks == 1) ? "" : "s",seconds,RECOMENDED_CUDA_BLOCK_SIZE);
    fflush(stdout);
  }
  // first call: CUDA initialization and a long warm-up so the GPU reaches its normal clock
  search_cuda_per_thread = CUDA_PER_THREAD;
  (void)measure(&job,CUDA_BATCH,2.0,&counter);

  // step 5: generic kernel vs fast kernel, with the default per_thread and batch
  search_cuda_allow_fast = 0;
  double generic = measure(&job,CUDA_BATCH,seconds,&counter);
  const char *generic_name = search_cuda_last_kernel;
  search_cuda_allow_fast = 1;
  double fast = measure(&job,CUDA_BATCH,seconds,&counter);

  // what the compiler made of the fast kernel: registers per thread, local memory (stack + spills), and how many
  // blocks of RECOMENDED_CUDA_BLOCK_SIZE threads fit on one SM at the same time (occupancy)
  // (the kernel the last call used: search_cuda_fast_kernel, search_cuda_fast_crc_kernel for PNG, or the generic one)
  int regs = 0,local = 0,blocks = 0;
  CUfunction kf = search_cuda_cd.cu_kernel;
  CU_CALL( cuFuncGetAttribute , (&regs,CU_FUNC_ATTRIBUTE_NUM_REGS,kf) );
  CU_CALL( cuFuncGetAttribute , (&local,CU_FUNC_ATTRIBUTE_LOCAL_SIZE_BYTES,kf) );
  CU_CALL( cuOccupancyMaxActiveBlocksPerMultiprocessor , (&blocks,kf,RECOMENDED_CUDA_BLOCK_SIZE,0) );
  if(quick)
  {
    printf("block %4d  %-8s kernel: %3d registers, %4d bytes local, %2d blocks/SM = %4d threads/SM  |  generic %.4g  %s %.4g attempts/min (%+.1f%%)\n",
           RECOMENDED_CUDA_BLOCK_SIZE,search_cuda_last_kernel,regs,local,blocks,blocks * RECOMENDED_CUDA_BLOCK_SIZE,generic,
           search_cuda_last_kernel,fast,100.0 * (fast / generic - 1.0));
    free(f.data);
    return 0;
  }
  printf("fast kernel: %d registers, %d bytes local memory, %d blocks/SM = %d threads/SM\n",regs,local,blocks,
         blocks * RECOMENDED_CUDA_BLOCK_SIZE);
  printf("kernel %-8s %.4g attempts/min\nkernel %-8s %.4g attempts/min (%+.1f%%)  <- used in the sweep below\n",generic_name,generic,
         search_cuda_last_kernel,fast,100.0 * (fast / generic - 1.0));

  printf("\nattempts/min (x 1e12)\n%-11s","per_thread");
  for(int b = 0;b < N_B;b++)
    printf("   2^%-4d",batch_log2_list[b]);
  printf("   <- batch\n");
  for(int p = 0;p < N_PT;p++)
  {
    printf("%-11u",per_thread_list[p]);
    fflush(stdout);
    search_cuda_per_thread = per_thread_list[p];
    for(int b = 0;b < N_B;b++)
    {
      table[p][b] = measure(&job,1ull << batch_log2_list[b],seconds,&counter);
      printf("   %6.3f",table[p][b] * 1.0e-12);
      fflush(stdout);
      if(table[p][b] > table[best_p][best_b])
      {
        best_p = p;
        best_b = b;
      }
      if(csv != NULL)
        fprintf(csv,"%s,%d,%u,%d,%.0f\n",file_name,job.n_tail_chunks,per_thread_list[p],batch_log2_list[b],table[p][b]);
    }
    printf("\n");
  }
  if(csv != NULL)
    fclose(csv);

  // values within 1% of the best are measurement noise: prefer the smallest batch among them (more responsive)
  for(int p = 0;p < N_PT;p++)
    for(int b = 0;b < N_B;b++)
      if(table[p][b] >= 0.99 * table[best_p][best_b] && batch_log2_list[b] < batch_log2_list[best_b])
      {
        best_p = p;
        best_b = b;
      }
  printf("\nfastest (smallest batch within 1%% of the maximum): per_thread %u, batch 2^%d -> %.4g attempts/min\n",
         per_thread_list[best_p],batch_log2_list[best_b],table[best_p][best_b]);
  for(int p = 0;p < N_PT;p++)
    for(int b = 0;b < N_B;b++)
      if(per_thread_list[p] == (u32_t)CUDA_PER_THREAD && (1ull << batch_log2_list[b]) == (u64_t)CUDA_BATCH)
        printf("current defaults:                                  per_thread %u, batch 2^%d -> %.4g attempts/min (%+.1f%%)\n",
               per_thread_list[p],batch_log2_list[b],table[p][b],100.0 * (table[best_p][best_b] / table[p][b] - 1.0));
  free(f.data);
  return 0;
}
