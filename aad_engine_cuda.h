//
// AAD_A1 --- CUDA engine (mandatory, group 2): the host side of search_cuda_kernel (aad_search_cuda_kernel.cu)
//
// follows the engine interface of aad_search.h (search_engine_t), so sha1_search, search_tests and the benchmark
// use it like any other engine:  ./sha1_search -e cuda FILE
//
//   first call:   initialize CUDA (load search_cuda_kernel.cubin from the current folder, or $AAD_CUDA_KERNEL),
//                 copy the PNG CRC table
//   every call:   copy the job to c_job only if it changed, choose the kernel, reset the hit counter, launch,
//                 copy the hits back
//   kernels:      search_cuda_fast_kernel (step 5) for 1 tail chunk without CRC (PPM, PDF, GZIP),
//                 search_cuda_fast_crc_kernel (step 8) for 1 tail chunk with the PNG CRC, search_cuda_kernel otherwise
//   hits:         returned in increasing order; never lost when a launch finds more than CUDA_MAX_HITS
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

// tuning (step 4, cuda_tune): the defaults below are the fastest values measured on the RTX 4090 (any GPU with
// thousands of threads should be near its best with them: per thread 128..4096 were within 2% there); for another GPU
// run make cuda_tune && ./cuda_tune and build with make CUDA=1 CUDA_PER_THREAD=... CUDA_BATCH=... (or -D...), or set
// search_cuda_per_thread at run time (cuda_tune); the batch is the engine's entry in aad_engines.h
#ifndef CUDA_PER_THREAD
# define CUDA_PER_THREAD 512u           // counters per thread (cuda_tune, RTX 4090: 128..4096 within 2%, 64 is -3%)
#endif
#ifndef CUDA_BATCH
# define CUDA_BATCH      (1ull << 30)   // counters per search_cuda() call (one kernel launch)
#endif
#ifndef CUDA_MAX_LAUNCH
# define CUDA_MAX_LAUNCH (1ull << 36)   // larger counts are split into launches of this size (grid size limit)
#endif

static u32_t search_cuda_per_thread = CUDA_PER_THREAD;
static int search_cuda_allow_fast = 1; // 0: always the generic kernel (cuda_tune compares both)

static cuda_data_t search_cuda_cd;
static CUfunction search_cuda_generic;   // search_cuda_kernel: any job
static CUfunction search_cuda_fast;      // search_cuda_fast_kernel: 1 tail chunk, no CRC (step 5)
static CUfunction search_cuda_fast_crc;  // search_cuda_fast_crc_kernel: 1 tail chunk, PNG CRC after the nonce (step 8)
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
  // the kernel file (make builds it in the project folder); AAD_CUDA_KERNEL=path to run the programs from elsewhere
  char *kernel_file = getenv("AAD_CUDA_KERNEL"); // char *, like cubin_file_name in the teacher's cuda_data_t
  search_cuda_cd.cubin_file_name = (kernel_file != NULL && kernel_file[0] != '\0') ? kernel_file : "search_cuda_kernel.cubin";
  search_cuda_cd.kernel_name = "search_cuda_kernel";
  search_cuda_cd.data_size[0] = (1u + 2u * (u32_t)CUDA_MAX_HITS) * (u32_t)sizeof(u32_t); // storage: hit count + hits
  search_cuda_cd.data_size[1] = 0u;
  initialize_cuda(&search_cuda_cd);
  search_cuda_generic = search_cuda_cd.cu_kernel;
  CU_CALL( cuModuleGetFunction , (&search_cuda_fast,search_cuda_cd.cu_module,"search_cuda_fast_kernel") );
  CU_CALL( cuModuleGetFunction , (&search_cuda_fast_crc,search_cuda_cd.cu_module,"search_cuda_fast_crc_kernel") );
  CU_CALL( cuModuleGetGlobal , (&d_crc,&size,search_cuda_cd.cu_module,"c_crc_table") );
  CU_CALL( cuMemcpyHtoD , (d_crc,png_crc_table,sizeof(png_crc_table)) );
  atexit(search_cuda_cleanup);
  search_cuda_ready = 1;
}

// which kernel can run this job: the fast kernels need one tail chunk; with a PNG CRC also the per-digit CRC tables
// (crc_fast, J2) and the CRC after the nonce (the window counter never touches the bytes after the last digit)
static CUfunction search_cuda_pick_kernel(const search_job_t *job)
{
  if(search_cuda_allow_fast && job->n_tail_chunks == 1)
  {
    if(job->crc_pos < 0)
    {
      search_cuda_last_kernel = "fast";
      return search_cuda_fast;
    }
    if(job->crc_fast && job->crc_pos >= job->nonce_pos + job->nonce_len && job->crc_pos + 4 <= 64)
    {
      search_cuda_last_kernel = "fast_crc";
      return search_cuda_fast_crc;
    }
  }
  search_cuda_last_kernel = "generic";
  return search_cuda_generic;
}

// one kernel launch on counters first .. first+count-1 (count <= CUDA_MAX_LAUNCH): returns the TOTAL number of hits,
// the first min(total, CUDA_MAX_HITS) of them (in any order) are in the host copy of the storage
static int search_cuda_launch(u64_t first,u64_t count)
{
  u32_t *storage = (u32_t *)search_cuda_cd.host_data[0],per_thread = (search_cuda_per_thread < 1u) ? 1u : search_cuda_per_thread;
  u64_t n_threads = (count + per_thread - 1u) / per_thread;

  storage[0] = 0u; // reset the hit counter
  host_to_device_copy(&search_cuda_cd,0);
  search_cuda_cd.block_dim_x = (u32_t)RECOMENDED_CUDA_BLOCK_SIZE;
  search_cuda_cd.grid_dim_x = (u32_t)((n_threads + RECOMENDED_CUDA_BLOCK_SIZE - 1u) / RECOMENDED_CUDA_BLOCK_SIZE);
  search_cuda_cd.n_kernel_arguments = 4;
  search_cuda_cd.arg[0] = &first;
  search_cuda_cd.arg[1] = &count;
  search_cuda_cd.arg[2] = &per_thread;
  search_cuda_cd.arg[3] = &search_cuda_cd.device_data[0];
  launch_kernel(&search_cuda_cd); // waits for the kernel
  device_to_host_copy(&search_cuda_cd,0);
  return (int)storage[0];
}

// counters first .. first+count-1: adds the hits to hits[*stored ..] (at most max_hits in total) and returns the TOTAL;
// a launch stores at most CUDA_MAX_HITS hits, so when one launch finds more and the caller still has room for them
// (only with few zero bits) the range is searched again in two halves, until every hit the caller wants is stored
static int search_cuda_range(u64_t first,u64_t count,u64_t *hits,int max_hits,int *stored)
{
  int n = search_cuda_launch(first,count);
  if(n > CUDA_MAX_HITS && max_hits - *stored > CUDA_MAX_HITS && count > 1u)
  {
    u64_t half = count / 2u;
    int n1 = search_cuda_range(first,half,hits,max_hits,stored);
    return n1 + search_cuda_range(first + half,count - half,hits,max_hits,stored);
  }
  const u32_t *storage = (const u32_t *)search_cuda_cd.host_data[0];
  for(int i = 0;i < n && i < CUDA_MAX_HITS && *stored < max_hits;i++)
    hits[(*stored)++] = (u64_t)storage[1 + 2 * i] | ((u64_t)storage[2 + 2 * i] << 32);
  return n;
}

static int search_cuda_compare(const void *x,const void *y)
{
  u64_t a = *(const u64_t *)x,b = *(const u64_t *)y;
  return (a > b) - (a < b);
}

__attribute__((unused))
static int search_cuda(const search_job_t *job,u64_t first,u64_t count,u64_t *hits,int max_hits)
{
  int total = 0,stored = 0;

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
  // 2. the kernel: a fast one when the job allows it, otherwise the generic one
  search_cuda_cd.cu_kernel = search_cuda_pick_kernel(job);
  // 3. launches of at most CUDA_MAX_LAUNCH counters (a huge count would overflow the grid size)
  for(u64_t done = 0u;done < count;)
  {
    u64_t piece = (count - done < CUDA_MAX_LAUNCH) ? count - done : CUDA_MAX_LAUNCH;
    total += search_cuda_range(first + done,piece,hits,max_hits,&stored);
    done += piece;
  }
  // 4. the hits in increasing order, like the CPU engines (sha1_search reports hits[0] as the first hit)
  qsort(hits,(size_t)stored,sizeof(u64_t),search_cuda_compare);
  return total;
}

#endif
