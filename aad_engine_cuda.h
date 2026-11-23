//
// AAD_A1 --- CUDA engine (mandatory, group 2): the host side of search_cuda_kernel (aad_search_cuda_kernel.cu)
//
// follows the engine interface of aad_search.h (search_engine_t), so sha1_search, search_tests and the benchmark
// use it like any other engine:  ./sha1_search -e cuda FILE
//
//   first call:   initialize CUDA (load search_cuda_kernel.cubin from the current folder), copy the PNG CRC table
//   every call:   copy the job to c_job only if it changed, choose the kernel, reset the hit counter, launch,
//                 copy the hits back
//   kernels:      search_cuda_fast_kernel (step 5) for 1 tail chunk without CRC, search_cuda_kernel for everything else
//   program end:  terminate_cuda() (atexit)
//
// decisions: driver API (like the teacher), CUDA_PER_THREAD consecutive counters per thread (contiguous split,
//            odometer), job in __constant__ memory, hits with atomicAdd, batch of CUDA_BATCH counters (aad_engines.h)
//
// build: only when AAD_CUDA is defined (make CUDA=1 ...), needs -I$(CUDA_DIR)/include and -lcuda
//
// requires: aad_search.h, aad_cuda_utilities.h
//

#ifndef AAD_ENGINE_CUDA
#define AAD_ENGINE_CUDA

#include "aad_cuda_utilities.h"

// tuning (step 4, cuda_tune): the defaults below are the fastest values measured on the RTX 4090;
// override at compile time with -DCUDA_PER_THREAD=... / -DCUDA_BATCH=..., or at run time (cuda_tune) through
// search_cuda_per_thread (the batch is the engine's entry in aad_engines.h)
#ifndef CUDA_PER_THREAD
# define CUDA_PER_THREAD 512u           // counters per thread (cuda_tune, RTX 4090: 128..4096 within 2%, 64 is -3%)
#endif
#ifndef CUDA_BATCH
# define CUDA_BATCH      (1ull << 30)   // counters per search_cuda() call (one kernel launch)
#endif

static u32_t search_cuda_per_thread = CUDA_PER_THREAD;
static int search_cuda_allow_fast = 1; // 0: always the generic kernel (cuda_tune compares both)

static cuda_data_t search_cuda_cd;
static CUfunction search_cuda_generic;   // search_cuda_kernel: any job
static CUfunction search_cuda_fast;      // search_cuda_fast_kernel: 1 tail chunk, no CRC (step 5)
static const char *search_cuda_last_kernel = "none"; // name of the kernel used by the last call (for messages)
static search_job_t search_cuda_job; // copy of the job that is in c_job (to copy it again only when it changes)
static int search_cuda_ready = 0;

static void search_cuda_cleanup(void)
{
  terminate_cuda(&search_cuda_cd);
}

static void search_cuda_init(void)
{
  CUdeviceptr d_crc;
  size_t size;

  memset(&search_cuda_cd,0,sizeof(search_cuda_cd));
  search_cuda_cd.device_number = 0;
  search_cuda_cd.cubin_file_name = "search_cuda_kernel.cubin";
  search_cuda_cd.kernel_name = "search_cuda_kernel";
  search_cuda_cd.data_size[0] = (1u + 2u * (u32_t)CUDA_MAX_HITS) * (u32_t)sizeof(u32_t); // storage: hit count + hits
  search_cuda_cd.data_size[1] = 0u;
  initialize_cuda(&search_cuda_cd);
  search_cuda_generic = search_cuda_cd.cu_kernel;
  CU_CALL( cuModuleGetFunction , (&search_cuda_fast,search_cuda_cd.cu_module,"search_cuda_fast_kernel") );
  CU_CALL( cuModuleGetGlobal , (&d_crc,&size,search_cuda_cd.cu_module,"c_crc_table") );
  CU_CALL( cuMemcpyHtoD , (d_crc,png_crc_table,sizeof(png_crc_table)) );
  atexit(search_cuda_cleanup);
  search_cuda_ready = 1;
}

__attribute__((unused))
static int search_cuda(const search_job_t *job,u64_t first,u64_t count,u64_t *hits,int max_hits)
{
  u32_t *storage,per_thread = (search_cuda_per_thread < 1u) ? 1u : search_cuda_per_thread;
  u64_t n_threads;

  if(count == 0u)
    return 0;
  if(!search_cuda_ready)
    search_cuda_init();
  // 1. the job (only when it changed: usually once per program)
  if(search_cuda_ready == 1 || memcmp(job,&search_cuda_job,sizeof(*job)) != 0)
  {
    CUdeviceptr d_job;
    size_t size;
    CU_CALL( cuModuleGetGlobal , (&d_job,&size,search_cuda_cd.cu_module,"c_job") );
    if(size != sizeof(*job))
    {
      fprintf(stderr,"search_cuda: c_job has %zu bytes on the GPU but search_job_t has %zu on the CPU\n",size,sizeof(*job));
      exit(1);
    }
    CU_CALL( cuMemcpyHtoD , (d_job,job,sizeof(*job)) );
    memcpy(&search_cuda_job,job,sizeof(*job));
    search_cuda_ready = 2;
  }
  // 2. the kernel: the fast one (step 5) when the job allows it, otherwise the generic one
  if(search_cuda_allow_fast && job->n_tail_chunks == 1 && job->crc_pos < 0)
  {
    search_cuda_cd.cu_kernel = search_cuda_fast;
    search_cuda_last_kernel = "fast";
  }
  else
  {
    search_cuda_cd.cu_kernel = search_cuda_generic;
    search_cuda_last_kernel = "generic";
  }
  // 3. reset the hit counter
  storage = (u32_t *)search_cuda_cd.host_data[0];
#ifdef CUDA_OPT_E
  // E: clear only the hit counter (4 bytes) instead of copying the whole storage
  (void)host_to_device_copy; // the teacher's copy functions are not used with E (and -Werror rejects unused functions)
  (void)device_to_host_copy;
  CU_CALL( cuMemsetD32Async , (search_cuda_cd.device_data[0],0u,1u,search_cuda_cd.cu_stream) );
#else
  storage[0] = 0u;
  host_to_device_copy(&search_cuda_cd,0);
#endif
  // 4. launch: one thread per CUDA_PER_THREAD counters, rounded up to whole blocks
  n_threads = (count + per_thread - 1u) / per_thread;
  search_cuda_cd.block_dim_x = (u32_t)RECOMENDED_CUDA_BLOCK_SIZE;
  search_cuda_cd.grid_dim_x = (u32_t)((n_threads + RECOMENDED_CUDA_BLOCK_SIZE - 1u) / RECOMENDED_CUDA_BLOCK_SIZE);
  search_cuda_cd.n_kernel_arguments = 4;
  search_cuda_cd.arg[0] = &first;
  search_cuda_cd.arg[1] = &count;
  search_cuda_cd.arg[2] = &per_thread;
  search_cuda_cd.arg[3] = &search_cuda_cd.device_data[0];
  launch_kernel(&search_cuda_cd); // waits for the kernel
  // 5. the hits (in any order)
#ifdef CUDA_OPT_E
  // E: read the hit counter first, then only the hits that were stored (usually none)
  CU_CALL( cuMemcpyDtoH , ((void *)storage,search_cuda_cd.device_data[0],sizeof(u32_t)) );
  if(storage[0] > 0u)
  {
    u32_t stored = (storage[0] < (u32_t)CUDA_MAX_HITS) ? storage[0] : (u32_t)CUDA_MAX_HITS;
    CU_CALL( cuMemcpyDtoH , ((void *)&storage[1],search_cuda_cd.device_data[0] + sizeof(u32_t),2u * stored * sizeof(u32_t)) );
  }
#else
  device_to_host_copy(&search_cuda_cd,0);
#endif
  int n = (int)storage[0];
  for(int i = 0;i < n && i < max_hits && i < CUDA_MAX_HITS;i++)
    hits[i] = (u64_t)storage[1 + 2 * i] | ((u64_t)storage[2 + 2 * i] << 32);
  return n;
}

#endif
