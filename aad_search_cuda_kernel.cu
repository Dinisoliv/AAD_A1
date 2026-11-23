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
//   3. (C) the next nonce without next_nonce(): next_nonce() reads and writes tail[] bytes at positions only known at
//      run time, which the GPU cannot do with registers (each access becomes a chain of selects over the 16 words);
//      instead the changing digits live in the WINDOW of words NK..NK+3 (constant indices, all registers), stored as
//      one big-endian 128-bit number s where each changing digit byte holds digit + (256 - radix):
//        - +1 on the last digit is a plain 128-bit addition: a digit at radix-1 holds 255, so it wraps to 0 and the
//          carry moves to the previous digit by itself
//        - a wrapped digit byte is 0 and must become 256 - radix (digit 0): found with a zero-byte test, fixed with +
//        - nonce byte = nonce_base + digit, so word = s + bb with bb = base bytes - (256 - radix) bytes (no byte ever
//          overflows or borrows, so plain 32-bit additions are exact)
//      about 30 simple instructions per attempt; a thread whose changing digits do not fit in 4 words (very rare: only
//      when its range crosses a long carry) uses the old loop with next_nonce()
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

//
// step 7, two small savings in the window loop (both on; make cuda_variants measures them; -DCUDA_OPT_B=0 or
// -DCUDA_OPT_D=0 switches one off). RTX 4090, 3 x 60 s: 2.466e12 -> 2.508e12 attempts/min (+1.7%), attempts/J +2.3%
//   CUDA_OPT_B  message schedule: XOR first the words that are constant in the thread, so the compiler computes that
//               part once, outside the loop (+1.3..1.6% alone)
//   CUDA_OPT_D  hit test without the addition: (h4 + ROTATE(a,30)) & mask == 0  <=>  (a & m2) == t2, with m2 and t2
//               computed once (mask and target rotated by 2) (+0.2..0.7% alone, within the noise)
//   tried and dropped (no gain): copying back only the hits that exist (E), and __launch_bounds__ with 7 or 8 blocks
//   per SM (J): 7 blocks = same speed, 8 blocks = 64 registers with spills, -2.6%
//

#ifndef CUDA_OPT_B
# define CUDA_OPT_B 1
#endif
#ifndef CUDA_OPT_D
# define CUDA_OPT_D 1
#endif

// B: w[t] = ROTATE(w[t-3] ^ w[t-8] ^ w[t-14] ^ w[t-16],1), the words that are constant in this thread first
// (word i < 16 is constant when it is outside the window NK..NK+WS-1; NK and WS are template constants, so the ifs
// disappear at compile time)
#define FAST_CONST_WORD(i)  ((i) < 16 && ((i) < NK || (i) >= NK + WS))
#define FAST_D_TERM(i)      do { if(FAST_CONST_WORD(i)) cst ^= w[(i) & 15]; else var ^= w[(i) & 15]; } while(0)
#define SHA1_D_FAST(t)                                                                       \
  do                                                                                         \
  {                                                                                          \
    u32_t cst = 0u,var = 0u;                                                                 \
    FAST_D_TERM((t) - 16);                                                                   \
    FAST_D_TERM((t) - 14);                                                                   \
    FAST_D_TERM((t) - 8);                                                                    \
    FAST_D_TERM((t) - 3);                                                                    \
    w[(t) & 15] = ROTATE(cst ^ var,1);                                                       \
  }                                                                                          \
  while(0)
#if CUDA_OPT_B
# define SHA1_D_WINDOW(t)  SHA1_D_FAST(t)
#else
# define SHA1_D_WINDOW(t)  SHA1_D(t)
#endif
#define SHA1_ROUND_WINDOW(t)                                       \
  do                                                               \
  {                                                                \
    if((t) >= 16) SHA1_D_WINDOW(t);                                \
    if((t) < 20)      SHA1_S(SHA1_F1,t,SHA1_K1);                   \
    else if((t) < 40) SHA1_S(SHA1_F2,t,SHA1_K2);                   \
    else if((t) < 60) SHA1_S(SHA1_F3,t,SHA1_K3);                   \
    else              SHA1_S(SHA1_F4,t,SHA1_K4);                   \
  }                                                                \
  while(0)

// counters first+start .. first+end-1, words 0..NK-1 of tail[] do not change in this range; next nonce with
// next_nonce() (the step 5 loop, now only the fallback of the loop below)
template <int NK>
__device__ static void search_cuda_fast_loop_odometer(u32_t *tail,u64_t first,u64_t start,u64_t end,u32_t mask,u32_t *storage)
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

// the same with the window of item 3: changing digit bytes are pc..pl (tail offsets), all inside words NK..NK+3
//
// CRC = true (PNG, step 8): the 4 CRC bytes at tail offset cp (after the nonce) are also inside the window; they are
// kept as a separate register crc (the window words hold 0 there) and updated with the per-digit tables of J2
// (crc_digit, aad_file_core.h), in shared memory:
//   x_tab[j * radix + d] = crc_digit[j][d] ^ crc_digit[j][d - 1]  (digit j went from d - 1 to d; d = 0: from radix - 1)
//   w_tab[m] = x_tab[last digit][0] ^ ... ^ x_tab[m-th digit from the end][0]  (the last m digits wrapped to 0)
// +1 on the counter = the last m digits wrap (m = number of wrapped bytes, from the zero-byte test of the increment)
// and the digit before them goes up by one, so  crc ^= w_tab[m] ^ x_tab[that digit][its new value]
// (two shared memory reads and about 30 instructions per attempt, the same for every thread: no divergence)
//
__device__ static u32_t popc32(u32_t x)
{
#ifdef __CUDA_ARCH__
  return (u32_t)__popc(x);
#else
  return (u32_t)__builtin_popcount(x);
#endif
}

template <int NK,bool CRC>
__device__ static void search_cuda_fast_loop(const u32_t *tail,u64_t first,u64_t start,u64_t end,u32_t mask,
                                             u32_t *storage,int pc,int pl,const u32_t *x_tab,const u32_t *w_tab)
{
  constexpr int WS = (16 - NK < 4) ? 16 - NK : 4; // window size (smaller at the end of the chunk)
  const u32_t ex = (u32_t)(256 - c_job.radix) & 0xFFu;
  u32_t wc[16],w[16],s[WS],bb[WS],hm[WS],inc[WS],a,b,c,d,e;
  u32_t crc = 0u,crc_hi_sel = 0u,crc_lo_sel = 0u,crc_sh = 0u;
  int crc_wi = -10,np = c_job.nonce_pos,radix = c_job.radix;

#pragma unroll
  for(int i = 0;i < 16;i++)
    wc[i] = tail[i];
  if(CRC)
  { // the CRC as written by write_nonce(), then 0 in its bytes; crc_wi = its window word, crc_sh = 8 * byte offset
    int cp = c_job.crc_pos;
    crc = (tail_get_byte(tail,cp) << 24) | (tail_get_byte(tail,cp + 1) << 16) | (tail_get_byte(tail,cp + 2) << 8) |
          tail_get_byte(tail,cp + 3);
    crc_wi = (cp >> 2) - NK;
    crc_sh = 8u * (u32_t)(cp & 3);
    crc_hi_sel = 0xFFFFFFFFu >> crc_sh;                           // CRC bits in word crc_wi
    crc_lo_sel = (crc_sh == 0u) ? 0u : 0xFFFFFFFFu << (32u - crc_sh); // CRC bits in word crc_wi + 1
  }
  // the window: s (digits + ex), bb (to get the word back), hm (0x80 in each changing byte), inc (+1 on the last digit)
#pragma unroll
  for(int i = 0;i < WS;i++)
  {
    u32_t base = 0u,exw = 0u,h = 0u,word = tail[NK + i];
    for(int k = 0;k < 4;k++)
    {
      int pos = 4 * (NK + i) + k,shift = 8 * (3 - k);
      if(pos >= pc && pos <= pl)
      {
        base |= (u32_t)c_job.nonce_base[pos - np] << shift;
        exw |= ex << shift;
        h |= 0x80u << shift;
      }
    }
    if(CRC)
      word &= ~(((i == crc_wi) ? crc_hi_sel : 0u) | ((i == crc_wi + 1) ? crc_lo_sel : 0u));
    bb[i] = base - exw;
    s[i] = word - bb[i];
    hm[i] = h;
    inc[i] = ((pl >> 2) == NK + i) ? 1u << (8 * (3 - (pl & 3))) : 0u;
  }
  // rounds 0..NK-1: once
  a = c_job.midstate[0];
  b = c_job.midstate[1];
  c = c_job.midstate[2];
  d = c_job.midstate[3];
  e = c_job.midstate[4];
#pragma unroll
  for(int t = 0;t < NK;t++)
  {
    w[t] = wc[t];
    SHA1_S(SHA1_F1,t,SHA1_K1);
  }
  const u32_t a0 = a,b0 = b,c0 = c,d0 = d,e0 = e,h4 = c_job.midstate[4];
#if CUDA_OPT_D
  // (h4 + r) & mask == 0  <=>  r & mask == (0 - h4) & mask (mask = low bits), and r = ROTATE(a,30): rotate both by 2
  const u32_t tg = (0u - h4) & mask,m2 = ROTATE(mask,2),t2 = ROTATE(tg,2);
#else
  (void)h4;
#endif
  for(u64_t k = start;k < end;k++)
  {
    // the 16 words: constants, except the window (+ the CRC, placed big-endian at its byte offset)
#pragma unroll
    for(int i = 0;i < 16;i++)
      w[i] = wc[i];
    u32_t crc_hi = 0u,crc_lo = 0u;
    if(CRC)
    {
      crc_hi = crc >> crc_sh;
      crc_lo = (crc_sh == 0u) ? 0u : crc << (32u - crc_sh);
    }
#pragma unroll
    for(int i = 0;i < WS;i++)
    {
      w[NK + i] = s[i] + bb[i];
      if(CRC)
        w[NK + i] ^= ((i == crc_wi) ? crc_hi : 0u) ^ ((i == crc_wi + 1) ? crc_lo : 0u);
    }
    a = a0;
    b = b0;
    c = c0;
    d = d0;
    e = e0;
    // rounds NK..75
#pragma unroll
    for(int t = NK;t < 76;t++)
      SHA1_ROUND_WINDOW(t);
#if CUDA_OPT_D
    if((a & m2) == t2) // hash[4] & mask == 0
#else
    if(((h4 + ROTATE(a,30)) & mask) == 0u) // hash[4]
#endif
    {
      u32_t idx = atomicAdd(&storage[0],1u);
      if(idx < CUDA_MAX_HITS)
      {
        storage[1u + 2u * idx] = (u32_t)(first + k);
        storage[2u + 2u * idx] = (u32_t)((first + k) >> 32);
      }
    }
    // next nonce: s + inc (128 bits, last word first), then the wrapped digit bytes (now 0) become ex
    u32_t carry = 0u,wrapped = 0u;
#pragma unroll
    for(int i = WS - 1;i >= 0;i--)
    {
      u64_t sum = (u64_t)s[i] + (u64_t)inc[i] + (u64_t)carry;
      s[i] = (u32_t)sum;
      carry = (u32_t)(sum >> 32);
      u32_t z = ~(((s[i] & 0x7F7F7F7Fu) + 0x7F7F7F7Fu) | s[i]) & hm[i]; // 0x80 in each changing byte that is 0
      s[i] += (z >> 7) * ex;
      if(CRC)
        wrapped += popc32(z);
    }
    if(CRC && k + 1u < end)
    { // the digit before the wrapped ones went up by one: its byte (tail offset pt) is read from the window
      int pt = pl - (int)wrapped,wi = (pt >> 2) - NK;
      u32_t sw = s[0];
#pragma unroll
      for(int i = 1;i < WS;i++)
        sw = (wi == i) ? s[i] : sw;
      u32_t digit = ((sw >> (8 * (3 - (pt & 3)))) - ex) & 0xFFu;
      crc ^= w_tab[wrapped] ^ x_tab[(pt - np) * radix + (int)digit];
    }
  }
}

#if RECOMENDED_CUDA_BLOCK_SIZE % 32 != 0
# error "RECOMENDED_CUDA_BLOCK_SIZE must be a multiple of 32 (warp_min() needs whole warps)"
#endif

// the smallest value among the 32 threads of a warp (every thread of the warp must call it: block sizes are multiples
// of 32); the CPU simulation of this file defines AAD_WARP_MIN and its own warp_min()
#ifndef AAD_WARP_MIN
__device__ static int warp_min(int v)
{
# if __CUDA_ARCH__ >= 800
  return __reduce_min_sync(0xFFFFFFFFu,v);
# else
  for(int o = 16;o > 0;o >>= 1)
  {
    int u = __shfl_xor_sync(0xFFFFFFFFu,v,o);
    v = (u < v) ? u : v;
  }
  return v;
# endif
}
#endif

template <bool CRC>
__device__ static void search_cuda_fast_entry(u64_t first,u64_t count,u32_t per_thread,u32_t *storage,
                                              const u32_t *x_tab,const u32_t *w_tab)
{
  u64_t n = (u64_t)threadIdx.x + (u64_t)blockDim.x * (u64_t)blockIdx.x;
  u64_t start = n * (u64_t)per_thread,end = 0u;
  u32_t tail[16];
  int active = (start < count),odometer = 0,nk = 15,pc = 0;
  int pl = c_job.nonce_pos + c_job.nonce_len - 1; // last nonce byte (last digit)

  // no early return before warp_min(): the threads with nothing to do (end of the last block) take part with nk = 15
  if(active)
  {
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
    pc = pl + 1 - changing; // first nonce byte that changes
    nk = pc >> 2;           // its word
    if(nk > 15)
      nk = 15; // only when the thread has a single counter (nothing changes)
    // the range wraps around the whole nonce (tiny nonces only), or the changing digits (and the CRC, which comes after
    // them) do not fit in the window (rare)
    int last_word = CRC ? ((c_job.crc_pos + 3) >> 2) : (pl >> 2);
    odometer = (x != y || last_word >= nk + 4);
  }
  // the same NK for the whole warp (the smallest one, which is correct for every thread: it only means more rounds per
  // attempt for some); with different NKs the threads of a warp would run several copies of the loop one after the
  // other (PDF, radix 10: in almost every warp 1 or 2 threads cross a multiple of 1000, so their NK is one less)
  // the odometer threads do not take part (nk = 15), so they cannot pull the others out of the window
  int nkw = warp_min(odometer ? 15 : nk);
  if(!active)
    return;
  u32_t mask = hit_mask(c_job.zero_bits);
  if(odometer)
  {
    search_cuda_fast_loop_odometer<0>(tail,first,start,end,mask,storage);
    return;
  }
  switch(nkw)
  {
#   define FAST_CASE(k) case k: search_cuda_fast_loop<k,CRC>(tail,first,start,end,mask,storage,pc,pl,x_tab,w_tab); break;
    FAST_CASE(0)  FAST_CASE(1)  FAST_CASE(2)  FAST_CASE(3)  FAST_CASE(4)  FAST_CASE(5)  FAST_CASE(6)  FAST_CASE(7)
    FAST_CASE(8)  FAST_CASE(9)  FAST_CASE(10) FAST_CASE(11) FAST_CASE(12) FAST_CASE(13) FAST_CASE(14) FAST_CASE(15)
#   undef FAST_CASE
  }
}

// the two kernels: without CRC (PPM, PDF, GZIP) and with the CRC (PNG; the host checks that crc_fast is set, the CRC
// comes after the nonce and everything is in one chunk)
extern "C" __global__ __launch_bounds__(RECOMENDED_CUDA_BLOCK_SIZE,1)
void search_cuda_fast_kernel(u64_t first,u64_t count,u32_t per_thread,u32_t *storage)
{
  search_cuda_fast_entry<false>(first,count,per_thread,storage,NULL,NULL);
}

extern "C" __global__ __launch_bounds__(RECOMENDED_CUDA_BLOCK_SIZE,1)
void search_cuda_fast_crc_kernel(u64_t first,u64_t count,u32_t per_thread,u32_t *storage)
{
  __shared__ u32_t x_tab[MAX_CRC_DIGIT_TABLE],w_tab[MAX_NONCE_LEN + 1];
  int r = c_job.radix,nl = c_job.nonce_len;

  // the tables of the CRC update, built by each block from c_job.crc_digit (radix * nonce_len <= MAX_CRC_DIGIT_TABLE)
  for(int i = (int)threadIdx.x;i < r * nl;i += (int)blockDim.x)
  {
    int dg = i % r;
    x_tab[i] = c_job.crc_digit[i] ^ c_job.crc_digit[i - dg + ((dg == 0) ? r - 1 : dg - 1)];
  }
  if(threadIdx.x == 0u)
  {
    u32_t acc = 0u;
    w_tab[0] = 0u;
    for(int m = 1;m <= nl;m++)
    {
      int j = nl - m; // digit index of the m-th digit from the end
      acc ^= c_job.crc_digit[j * r] ^ c_job.crc_digit[j * r + r - 1];
      w_tab[m] = acc;
    }
  }
  __syncthreads();
  search_cuda_fast_entry<true>(first,count,per_thread,storage,x_tab,w_tab);
}

#undef T
#undef C
#undef ROTATE
#undef FAST_CONST_WORD
#undef FAST_D_TERM
