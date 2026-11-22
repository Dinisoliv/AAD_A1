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


//
// step 2: the real search --- each thread searches per_thread consecutive counters (contiguous split)
//
//   thread n: counters first + n*per_thread ... first + n*per_thread + per_thread - 1 (only those < first + count)
//   write_nonce() once (divisions), then next_nonce() (odometer) for the rest
//   hits: storage[0] = number of hits (atomicAdd); hit i is stored as two words, storage[1+2i] (low) and storage[2+2i] (high)
//         only the first max_hits are stored, but storage[0] counts them all
//

extern "C" __global__ __launch_bounds__(RECOMENDED_CUDA_BLOCK_SIZE,1)
void search_cuda_kernel(u64_t first,u64_t count,u32_t per_thread,u32_t max_hits,u32_t *storage)
{
  u64_t n = (u64_t)threadIdx.x + (u64_t)blockDim.x * (u64_t)blockIdx.x;
  u64_t start = n * (u64_t)per_thread,end;
  u32_t tail[MAX_TAIL_CHUNKS * 16],hash[5],mask = hit_mask(c_job.zero_bits);

  if(start >= count)
    return; // the last block may have threads with nothing to do
  end = start + (u64_t)per_thread;
  if(end > count)
    end = count;
  for(int i = 0;i < 16 * c_job.n_tail_chunks;i++)
    tail[i] = c_job.tail[i];
  write_nonce(&c_job,tail,first + start);
  for(u64_t k = start;k < end;k++)
  {
    for(int i = 0;i < 5;i++)
      hash[i] = c_job.midstate[i];
    for(int c = 0;c < c_job.n_tail_chunks;c++)
      sha1_update_cuda(&tail[16 * c],hash);
    if((hash[4] & mask) == 0u)
    {
      u32_t idx = atomicAdd(&storage[0],1u);
      if(idx < max_hits)
      {
        storage[1u + 2u * idx] = (u32_t)(first + k);
        storage[2u + 2u * idx] = (u32_t)((first + k) >> 32);
      }
    }
    next_nonce(&c_job,tail);
  }
}
