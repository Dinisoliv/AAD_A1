//
// AAD_A1 --- CUDA engine kernels: step 1 (one attempt per thread, hash written back), step 2 (generic search),
//            step 5 (fast search for one tail chunk without CRC)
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
//         only the first CUDA_MAX_HITS are stored, but storage[0] counts them all
//

extern "C" __global__ __launch_bounds__(RECOMENDED_CUDA_BLOCK_SIZE,1)
void search_cuda_kernel(u64_t first,u64_t count,u32_t per_thread,u32_t *storage)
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
      if(idx < CUDA_MAX_HITS)
      {
        storage[1u + 2u * idx] = (u32_t)(first + k);
        storage[2u + 2u * idx] = (u32_t)((first + k) >> 32);
      }
    }
    next_nonce(&c_job,tail);
  }
}


//
// step 5: the fast kernel, for the usual case of ONE tail chunk and no PNG CRC (PPM, and PDF when the nonce is near
// the end of the file); the host uses search_cuda_kernel (above) for every other job
//
//   1. a thread searches per_thread consecutive counters, so only the LOW digits of its nonce change (512 counters,
//      radix 2: only the last ~10 nonce bytes); the words before the first byte that changes (word NK) are the same
//      for all its attempts, so SHA1 rounds 0..NK-1 always give the same a,b,c,d,e: computed ONCE per thread
//   2. a hit only depends on hash[4] = midstate[4] + e_80, and e_80 = d_79 = c_78 = ROTATE(b_77,30) = ROTATE(a_76,30):
//      rounds 76..79 are skipped
//   one attempt costs 76 - NK rounds instead of 80 (example PPM, 512 per thread: NK = 8 -> 68 rounds, 15% less work)
//
//   NK must be known at compile time, so that every round is unrolled with constant indices (all in registers):
//   search_cuda_fast_loop<NK> is a C++ template, and each thread jumps to the right copy with a switch
//   (threads of a warp almost always have the same NK, so they stay together)
//   the rounds use the teacher's SHA1_S (state mixing) and SHA1_D (data mixing) macros from aad_sha1.h
//

#define T                u32_t
#define C(c)             (c)
#define ROTATE(x,n)      (((x) << (n)) | ((x) >> (32 - (n))))

// round t of SHA1 (t is a constant after unrolling, so the ifs disappear at compile time)
#define SHA1_ROUND(t)                                              \
  do                                                               \
  {                                                                \
    if((t) >= 16) SHA1_D(t);                                       \
    if((t) < 20)      SHA1_S(SHA1_F1,t,SHA1_K1);                   \
    else if((t) < 40) SHA1_S(SHA1_F2,t,SHA1_K2);                   \
    else if((t) < 60) SHA1_S(SHA1_F3,t,SHA1_K3);                   \
    else              SHA1_S(SHA1_F4,t,SHA1_K4);                   \
  }                                                                \
  while(0)

// counters first+start .. first+end-1, words 0..NK-1 of tail[] do not change in this range
template <int NK>
__device__ static void search_cuda_fast_loop(u32_t *tail,u64_t first,u64_t start,u64_t end,u32_t mask,u32_t *storage)
{
  u32_t wc[16],w[16],a,b,c,d,e;

  // rounds 0..NK-1: once
#pragma unroll
  for(int i = 0;i < NK;i++)
    wc[i] = w[i] = tail[i];
  a = c_job.midstate[0];
  b = c_job.midstate[1];
  c = c_job.midstate[2];
  d = c_job.midstate[3];
  e = c_job.midstate[4];
#pragma unroll
  for(int t = 0;t < NK;t++)
    SHA1_S(SHA1_F1,t,SHA1_K1);
  const u32_t a0 = a,b0 = b,c0 = c,d0 = d,e0 = e,h4 = c_job.midstate[4];
  for(u64_t k = start;k < end;k++)
  {
    // the 16 words (SHA1_D overwrites w[], so they are set again for every attempt)
#pragma unroll
    for(int i = 0;i < 16;i++)
      w[i] = (i < NK) ? wc[i] : tail[i];
    a = a0;
    b = b0;
    c = c0;
    d = d0;
    e = e0;
    // rounds NK..75
#pragma unroll
    for(int t = NK;t < 76;t++)
      SHA1_ROUND(t);
    if(((h4 + ROTATE(a,30)) & mask) == 0u) // hash[4]
    {
      u32_t idx = atomicAdd(&storage[0],1u);
      if(idx < CUDA_MAX_HITS)
      {
        storage[1u + 2u * idx] = (u32_t)(first + k);
        storage[2u + 2u * idx] = (u32_t)((first + k) >> 32);
      }
    }
    next_nonce(&c_job,tail);
  }
}

extern "C" __global__ __launch_bounds__(RECOMENDED_CUDA_BLOCK_SIZE,1)
void search_cuda_fast_kernel(u64_t first,u64_t count,u32_t per_thread,u32_t *storage)
{
  u64_t n = (u64_t)threadIdx.x + (u64_t)blockDim.x * (u64_t)blockIdx.x;
  u64_t start = n * (u64_t)per_thread,end;
  u32_t tail[16];

  if(start >= count)
    return;
  end = start + (u64_t)per_thread;
  if(end > count)
    end = count;
  for(int i = 0;i < 16;i++)
    tail[i] = c_job.tail[i];
  write_nonce(&c_job,tail,first + start);
  // how many low digits change in this thread's range: the digits of the first and the last counter differ only there
  u64_t x = first + start,y = first + end - 1u,radix = (u64_t)c_job.radix;
  int changing = 0;
  while(x != y && changing < c_job.nonce_len)
  {
    x /= radix;
    y /= radix;
    changing++;
  }
  int nk = (c_job.nonce_pos + c_job.nonce_len - changing) >> 2; // word of the first nonce byte that changes
  if(nk > 15)
    nk = 15; // only when the thread has a single counter (nothing changes)
  u32_t mask = hit_mask(c_job.zero_bits);
  switch(nk)
  {
#   define FAST_CASE(k) case k: search_cuda_fast_loop<k>(tail,first,start,end,mask,storage); break;
    FAST_CASE(0)  FAST_CASE(1)  FAST_CASE(2)  FAST_CASE(3)  FAST_CASE(4)  FAST_CASE(5)  FAST_CASE(6)  FAST_CASE(7)
    FAST_CASE(8)  FAST_CASE(9)  FAST_CASE(10) FAST_CASE(11) FAST_CASE(12) FAST_CASE(13) FAST_CASE(14) FAST_CASE(15)
#   undef FAST_CASE
  }
}

#undef T
#undef C
#undef ROTATE
