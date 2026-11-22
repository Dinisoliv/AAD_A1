//
// AAD_A1 --- CUDA engine, step 2 test: the search kernel
//
//   1. correctness: 16 zero bits, the same 2^21 counters as the scalar engine -> exactly the same hits (any order)
//   2. speed: 32 zero bits, 2^34 counters on the GPU -> attempts/min, and every hit checked with a full SHA1
//
// usage: ./cuda_step2 [FILE] [PER_THREAD]   (defaults: examples/example_frame_001.ppm, 64)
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
#include "aad_engine_scalar.h"
#include "aad_cuda_utilities.h"

#define MAX_HITS CUDA_MAX_HITS // from aad_search.h, the same value as in the kernel

static double now_seconds(void)
{
  struct timespec t;
  (void)clock_gettime(CLOCK_MONOTONIC,&t);
  return (double)t.tv_sec + 1.0e-9 * (double)t.tv_nsec;
}

static int compare_u64(const void *a,const void *b)
{
  u64_t x = *(const u64_t *)a,y = *(const u64_t *)b;
  return (x > y) - (x < y);
}

// copy the job to c_job, run the kernel on first .. first+count-1, return the number of hits (up to MAX_HITS stored)
static int run_gpu(cuda_data_t *cd,const search_job_t *job,u64_t first,u64_t count,u32_t per_thread,u64_t *hits,double *seconds)
{
  CUdeviceptr d_job;
  size_t size;
  u32_t *storage = (u32_t *)cd->host_data[0];
  u64_t n_threads = (count + per_thread - 1u) / per_thread;

  CU_CALL( cuModuleGetGlobal , (&d_job,&size,cd->cu_module,"c_job") );
  if(size != sizeof(*job))
  {
    fprintf(stderr,"c_job has %zu bytes on the GPU but search_job_t has %zu on the CPU\n",size,sizeof(*job));
    exit(1);
  }
  CU_CALL( cuMemcpyHtoD , (d_job,job,sizeof(*job)) );
  storage[0] = 0u;
  host_to_device_copy(cd,0);
  cd->block_dim_x = (u32_t)RECOMENDED_CUDA_BLOCK_SIZE;
  cd->grid_dim_x = (u32_t)((n_threads + RECOMENDED_CUDA_BLOCK_SIZE - 1u) / RECOMENDED_CUDA_BLOCK_SIZE);
  cd->n_kernel_arguments = 4;
  cd->arg[0] = &first;
  cd->arg[1] = &count;
  cd->arg[2] = &per_thread;
  cd->arg[3] = &cd->device_data[0];
  double t0 = now_seconds();
  launch_kernel(cd); // waits for the kernel to finish
  *seconds = now_seconds() - t0;
  device_to_host_copy(cd,0);
  u32_t n = storage[0];
  for(u32_t i = 0;i < n && i < MAX_HITS;i++)
    hits[i] = (u64_t)storage[1u + 2u * i] | ((u64_t)storage[2u + 2u * i] << 32);
  return (int)n;
}

int main(int argc,char **argv)
{
  const char *file_name = (argc > 1) ? argv[1] : "examples/example_frame_001.ppm";
  u32_t per_thread = (argc > 2) ? (u32_t)atoi(argv[2]) : 64u;
  static search_job_t job;
  static u64_t ref[MAX_HITS],got[MAX_HITS];
  file_buf_t f;
  cuda_data_t cd;
  CUdeviceptr d_crc;
  size_t size;
  double seconds;
  int ok = 1;

  if(per_thread < 1u)
    per_thread = 1u;
  // CUDA: cubin, kernel, storage for the hits
  memset(&cd,0,sizeof(cd));
  cd.device_number = 0;
  cd.cubin_file_name = "search_cuda_kernel.cubin";
  cd.kernel_name = "search_cuda_kernel";
  cd.data_size[0] = (1u + 2u * (u32_t)MAX_HITS) * (u32_t)sizeof(u32_t);
  cd.data_size[1] = 0u;
  initialize_cuda(&cd);
  CU_CALL( cuModuleGetGlobal , (&d_crc,&size,cd.cu_module,"c_crc_table") );
  CU_CALL( cuMemcpyHtoD , (d_crc,png_crc_table,sizeof(png_crc_table)) );

  // 1. correctness: same hits as scalar
  {
    const u64_t first = 12345u,count = 1u << 21;
    if(prepare_file(file_name,16,&f,&job) != 0)
      return 1;
    int n_ref = search_scalar(&job,first,count,ref,MAX_HITS);
    int n_got = run_gpu(&cd,&job,first,count,per_thread,got,&seconds);
    if(n_ref == n_got && n_ref <= (int)MAX_HITS)
    {
      qsort(ref,(size_t)n_ref,sizeof(u64_t),compare_u64);
      qsort(got,(size_t)n_got,sizeof(u64_t),compare_u64);
    }
    ok = (n_ref == n_got && memcmp(ref,got,(size_t)n_ref * sizeof(u64_t)) == 0);
    printf("1. 16 bits, %llu counters, %u per thread: scalar %d hits, cuda %d hits -> %s\n",(unsigned long long)count,per_thread,
           n_ref,n_got,ok ? "SAME HITS" : "DIFFERENT");
    free(f.data);
  }

  // 2. speed: 32 bits, 2^34 counters, every hit verified
  {
    const u64_t first = 0u,count = 1ull << 34;
    if(prepare_file(file_name,32,&f,&job) != 0)
      return 1;
    (void)run_gpu(&cd,&job,first,1u << 24,per_thread,got,&seconds); // warm-up
    int n_got = run_gpu(&cd,&job,first,count,per_thread,got,&seconds);
    printf("2. 32 bits, %llu counters in %.3f s: %.4g attempts/s, %.4g attempts/min, %d hits\n",(unsigned long long)count,seconds,
           (double)count / seconds,60.0 * (double)count / seconds,n_got);
    for(int i = 0;i < n_got && i < (int)MAX_HITS;i++)
    {
      file_buf_t g = { (u08_t *)malloc((size_t)f.size),f.size };
      u32_t hash[5];
      char hex[41];
      memcpy(g.data,f.data,(size_t)f.size);
      apply_counter(&job,got[i],&g);
      sha1_buffer(g.data,g.size,hash);
      sha1_to_hex(hash,hex);
      printf("   counter %llu: %s %s\n",(unsigned long long)got[i],hex,(hash[4] == 0u) ? "ok" : "WRONG");
      ok = ok && (hash[4] == 0u);
      free(g.data);
    }
    free(f.data);
  }

  terminate_cuda(&cd);
  printf("%s\n",ok ? "PASSED" : "FAILED");
  return !ok;
}
