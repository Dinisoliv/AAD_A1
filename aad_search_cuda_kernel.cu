//
// AAD_A1 --- CUDA engine, step 1: one thread = one attempt, the hash is written back for checking
//

#include "aad_data_types.h"
#include "aad_sha1.h"

// aad_search.h uses AAD_CRC_TABLE in update_tail_crc(); on the GPU it must be device memory
__constant__ u32_t c_crc_table[256];
#define AAD_CRC_TABLE c_crc_table
#include "aad_search.h"

// the job: written once by the host (cuModuleGetGlobal + cuMemcpyHtoD), read by every thread
__constant__ search_job_t c_job;

// SHA1_UPDATE for one message, like sha1_update() in aad_sha1_cpu.h
__device__ static void sha1_update_cuda(const u32_t *chunk_data,u32_t *hash)
{
# define T                u32_t
# define C(c)             (c)
# define ROTATE(x,n)      (((x) << (n)) | ((x) >> (32 - (n))))
# define CHUNK_DATA(idx)  chunk_data[idx]
# define HASH(idx)        hash[idx]
  SHA1_UPDATE();
# undef T
# undef C
# undef ROTATE
# undef CHUNK_DATA
# undef HASH
}

extern "C" __global__ __launch_bounds__(RECOMENDED_CUDA_BLOCK_SIZE,1)
void search_cuda_step1_kernel(u64_t first,u32_t *out_hash)
{
  u32_t n = (u32_t)threadIdx.x + (u32_t)blockDim.x * (u32_t)blockIdx.x;
  u32_t tail[MAX_TAIL_CHUNKS * 16],hash[5];

  for(int i = 0;i < 16 * c_job.n_tail_chunks;i++)
    tail[i] = c_job.tail[i];
  write_nonce(&c_job,tail,first + (u64_t)n);
  for(int i = 0;i < 5;i++)
    hash[i] = c_job.midstate[i];
  for(int c = 0;c < c_job.n_tail_chunks;c++)
    sha1_update_cuda(&tail[16 * c],hash);
  for(int i = 0;i < 5;i++)
    out_hash[5u * n + (u32_t)i] = hash[i];
}
