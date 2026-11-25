//
// AAD_A1 --- Metal engine kernels (Group 1, "other framework"): the search on an Apple GPU
//
// MTA: compiled at run time by aad_engine_metal.m (newLibraryWithSource), so no Xcode / offline metal compiler is needed
// MTC: the host puts aad_data_types.h and aad_sha1.h (the teacher's SHA1_UPDATE macro) in front of this text, because the
//      run-time compiler cannot follow #include of our files
// MTB: Metal requires an address space on every pointer (thread, constant, device), so the helpers of aad_search.h cannot
//      be included as they are; they are copied here with the address spaces added (same code, same names); the job
//      layout is checked against the C struct when the engine starts (metal_layout_kernel)
// MTE: the generic kernel, like search_cuda_kernel (CUDA step 2): any file type, PNG CRC included
//
//   thread n searches the counters first + n*per_thread ... (at most per_thread of them, only those < first + count):
//   write_nonce() once, then next_nonce() (odometer); a hit is stored with an atomic counter, only the first
//   METAL_MAX_HITS are stored but all of them are counted
//

#include <metal_stdlib>
using namespace metal;

#define MAX_TAIL_CHUNKS      4   // same values as aad_search.h (the layout check catches a difference)
#define MAX_NONCE_LEN       64
#define MAX_CRC_DIGIT_TABLE 256
#define METAL_MAX_HITS      256  // same value as aad_engine_metal.h

// copy of search_job_t (aad_search.h)
typedef struct
{
  u32_t midstate[5];
  u32_t tail[MAX_TAIL_CHUNKS * 16];
  int n_tail_chunks;
  long tail_file_offset;
  int tail_file_size;
  int nonce_pos;
  int nonce_len;
  int radix;
  u08_t nonce_base[MAX_NONCE_LEN];
  int zero_bits;
  int crc_pos;
  int crc_from;
  u32_t crc_init;
  int crc_fast;
  u32_t crc_const;
  u32_t crc_digit[MAX_CRC_DIGIT_TABLE];
}
search_job_t;

typedef struct
{
  u64_t first;      // first counter of this launch
  u64_t count;      // number of counters of this launch
  u32_t per_thread; // counters per GPU thread
}
metal_params_t;


//
// the helpers of aad_search.h, with address spaces (thread: the tail of one GPU thread; constant: the job, the CRC table)
//

static void tail_set_byte(thread u32_t *tail,int pos,u32_t value)
{
  int shift = 8 * (3 - (pos & 3));
  tail[pos >> 2] = (tail[pos >> 2] & ~(0xFFu << shift)) | ((value & 0xFFu) << shift);
}

static u32_t tail_get_byte(const thread u32_t *tail,int pos)
{
  return (tail[pos >> 2] >> (8 * (3 - (pos & 3)))) & 0xFFu;
}

static u32_t hit_mask(int zero_bits)
{
  return (zero_bits >= 32) ? 0xFFFFFFFFu : ((1u << zero_bits) - 1u);
}

static void update_tail_crc(constant search_job_t *job,constant u32_t *crc_table,thread u32_t *tail)
{
  u32_t crc;

  if(job->crc_pos < 0)
    return;
  if(job->crc_fast)
  {
    crc = job->crc_const;
    for(int i = 0;i < job->nonce_len;i++)
      crc ^= job->crc_digit[i * job->radix + (int)(tail_get_byte(tail,job->nonce_pos + i) - job->nonce_base[i])];
  }
  else
  {
    crc = job->crc_init;
    for(int p = job->crc_from;p < job->crc_pos;p++)
      crc = crc_table[(crc ^ tail_get_byte(tail,p)) & 0xFFu] ^ (crc >> 8);
    crc ^= 0xFFFFFFFFu;
  }
  tail_set_byte(tail,job->crc_pos + 0,crc >> 24);
  tail_set_byte(tail,job->crc_pos + 1,crc >> 16);
  tail_set_byte(tail,job->crc_pos + 2,crc >>  8);
  tail_set_byte(tail,job->crc_pos + 3,crc      );
}

static void write_nonce(constant search_job_t *job,constant u32_t *crc_table,thread u32_t *tail,u64_t counter)
{
  u64_t radix = (u64_t)job->radix;
  for(int i = job->nonce_len - 1;i >= 0;i--)
  {
    tail_set_byte(tail,job->nonce_pos + i,(u32_t)job->nonce_base[i] + (u32_t)(counter % radix));
    counter /= radix;
  }
  update_tail_crc(job,crc_table,tail);
}

static void next_nonce(constant search_job_t *job,constant u32_t *crc_table,thread u32_t *tail)
{
  u32_t delta = 0u;
  for(int i = job->nonce_len - 1;i >= 0;i--)
  {
    int pos = job->nonce_pos + i;
    u32_t digit = tail_get_byte(tail,pos) - (u32_t)job->nonce_base[i] + 1u;
    if(digit < (u32_t)job->radix)
    {
      tail_set_byte(tail,pos,(u32_t)job->nonce_base[i] + digit);
      if(job->crc_fast)
        delta ^= job->crc_digit[i * job->radix + (int)digit - 1] ^ job->crc_digit[i * job->radix + (int)digit];
      break;
    }
    tail_set_byte(tail,pos,(u32_t)job->nonce_base[i]);
    if(job->crc_fast)
      delta ^= job->crc_digit[i * job->radix + job->radix - 1] ^ job->crc_digit[i * job->radix];
  }
  if(job->crc_pos < 0)
    return;
  if(!job->crc_fast)
  {
    update_tail_crc(job,crc_table,tail);
    return;
  }
  for(int k = 0;k < 4;k++)
    tail_set_byte(tail,job->crc_pos + k,tail_get_byte(tail,job->crc_pos + k) ^ (delta >> (24 - 8 * k)));
}

// SHA1_UPDATE (the teacher's aad_sha1.h) for one chunk, like sha1_update() in aad_sha1_cpu.h
static void sha1_update_metal(const thread u32_t *chunk_data,thread u32_t *hash)
{
# define T                u32_t
# define C(c)             (c)
# define ROTATE(x,n)      rotate((x),(u32_t)(n))
# define CHUNK_DATA(idx)  chunk_data[idx]
# define HASH(idx)        hash[idx]
  SHA1_UPDATE();
# undef T
# undef C
# undef ROTATE
# undef CHUNK_DATA
# undef HASH
}


//
// layout check (MTB): the size and the offset of every field of search_job_t as seen by Metal; the host compares them
// with offsetof() in C and refuses to run if they differ
//

kernel void metal_layout_kernel(device u32_t *out [[buffer(0)]])
{
  out[0]  = (u32_t)sizeof(search_job_t);
  out[1]  = (u32_t)__builtin_offsetof(search_job_t,tail);
  out[2]  = (u32_t)__builtin_offsetof(search_job_t,n_tail_chunks);
  out[3]  = (u32_t)__builtin_offsetof(search_job_t,tail_file_offset);
  out[4]  = (u32_t)__builtin_offsetof(search_job_t,tail_file_size);
  out[5]  = (u32_t)__builtin_offsetof(search_job_t,nonce_pos);
  out[6]  = (u32_t)__builtin_offsetof(search_job_t,nonce_len);
  out[7]  = (u32_t)__builtin_offsetof(search_job_t,radix);
  out[8]  = (u32_t)__builtin_offsetof(search_job_t,nonce_base);
  out[9]  = (u32_t)__builtin_offsetof(search_job_t,zero_bits);
  out[10] = (u32_t)__builtin_offsetof(search_job_t,crc_pos);
  out[11] = (u32_t)__builtin_offsetof(search_job_t,crc_from);
  out[12] = (u32_t)__builtin_offsetof(search_job_t,crc_init);
  out[13] = (u32_t)__builtin_offsetof(search_job_t,crc_fast);
  out[14] = (u32_t)__builtin_offsetof(search_job_t,crc_const);
  out[15] = (u32_t)__builtin_offsetof(search_job_t,crc_digit);
  out[16] = (u32_t)sizeof(metal_params_t);
  out[17] = (u32_t)__builtin_offsetof(metal_params_t,per_thread);
}


//
// the fast search (MFA, MFB: like search_cuda_fast_kNN of CUDA step 5), for ONE tail chunk and NO CRC (PPM, PDF, GZIP)
//
//   1. a thread searches per_thread consecutive counters, so only its LOW digits change; the tail words before the
//      first byte that can change (word NK) are the same for all its attempts, so SHA1 rounds 0..NK-1 always give the
//      same a,b,c,d,e: computed ONCE per thread
//   2. a hit only depends on hash[4] = midstate[4] + e_80, and e_80 = ROTATE(a_76,30): rounds 76..79 are skipped
//   NK must be a compile-time constant, so that every round is unrolled with constant indices (registers):
//   metal_fast_loop<NK> is a template and each thread jumps to its copy with a switch
//   the next nonce still uses next_nonce() (CUDA step 5 did the same; its later 128-bit register counter is not ported)
//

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

// the rounds are written out with macros (like the teacher's SHA1_UPDATE), NOT with #pragma unroll loops: Metal's
// compiler did not unroll the long loops, so w[t] got run-time indices and went to slow memory (3.5..8x slower than
// the generic kernel); spelled out, every index is a constant and the ifs on NK disappear at compile time
#define FAST_X16(M) M(0) M(1) M(2) M(3) M(4) M(5) M(6) M(7) M(8) M(9) M(10) M(11) M(12) M(13) M(14) M(15)
#define FAST_X76(M) M(0) M(1) M(2) M(3) M(4) M(5) M(6) M(7) M(8) M(9) M(10) M(11) M(12) M(13) M(14) M(15) \
                      M(16) M(17) M(18) M(19) M(20) M(21) M(22) M(23) M(24) M(25) M(26) M(27) M(28) M(29) M(30) M(31) \
                      M(32) M(33) M(34) M(35) M(36) M(37) M(38) M(39) M(40) M(41) M(42) M(43) M(44) M(45) M(46) M(47) \
                      M(48) M(49) M(50) M(51) M(52) M(53) M(54) M(55) M(56) M(57) M(58) M(59) M(60) M(61) M(62) M(63) \
                      M(64) M(65) M(66) M(67) M(68) M(69) M(70) M(71) M(72) M(73) M(74) M(75)
#define FAST_INIT(t)   if((t) < NK) { wc[t] = w[t] = tail[t]; SHA1_ROUND(t); }
#define FAST_WORD(t)   w[t] = ((t) < NK) ? wc[t] : tail[t];
#define FAST_ROUND(t)  if((t) >= NK) SHA1_ROUND(t);

template <int NK>
static void metal_fast_loop(constant search_job_t *job,constant u32_t *crc_table,thread u32_t *tail,u64_t first,
                            u64_t start,u64_t end,u32_t mask,device atomic_uint *n_hits,device u64_t *hits)
{
# define T                u32_t
# define C(c)             (c)
# define ROTATE(x,n)      rotate((x),(u32_t)(n))
  u32_t wc[16],w[16],a,b,c,d,e,a0,b0,c0,d0,e0;

  // rounds 0..NK-1: once per thread
  a = job->midstate[0];
  b = job->midstate[1];
  c = job->midstate[2];
  d = job->midstate[3];
  e = job->midstate[4];
  FAST_X16(FAST_INIT)
  a0 = a; b0 = b; c0 = c; d0 = d; e0 = e;
  for(u64_t k = start;k < end;k++)
  {
    a = a0; b = b0; c = c0; d = d0; e = e0;
    FAST_X16(FAST_WORD)
    FAST_X76(FAST_ROUND) // rounds NK..75; 76..79 are not needed
    if(((job->midstate[4] + rotate(a,30u)) & mask) == 0u)
    {
      u32_t idx = atomic_fetch_add_explicit(n_hits,1u,memory_order_relaxed);
      if(idx < METAL_MAX_HITS)
        hits[idx] = first + k;
    }
    next_nonce(job,crc_table,tail);
  }
# undef T
# undef C
# undef ROTATE
}

kernel void metal_fast_kernel(constant search_job_t *job       [[buffer(0)]],
                              constant u32_t *crc_table        [[buffer(1)]],
                              constant metal_params_t *params  [[buffer(2)]],
                              device atomic_uint *n_hits       [[buffer(3)]],
                              device u64_t *hits               [[buffer(4)]],
                              uint n                           [[thread_position_in_grid]])
{
  u64_t start = (u64_t)n * (u64_t)params->per_thread,end;
  u32_t tail[16],mask = hit_mask(job->zero_bits);

  if(start >= params->count)
    return;
  end = start + (u64_t)params->per_thread;
  if(end > params->count)
    end = params->count;
  // the first digit that can change in this thread: the low L digits change, where L is the smallest number of digits
  // for which the counters of the first and the last attempt agree above them (everything changes if they never agree)
  u64_t lo = params->first + start,hi = params->first + end - 1u,radix = (u64_t)job->radix;
  int changing = 0;
  while(changing < job->nonce_len && lo != hi)
  {
    lo /= radix;
    hi /= radix;
    changing++;
  }
  int nk = (job->nonce_pos + job->nonce_len - changing) >> 2; // word of the first byte that can change
  // one NK per SIMD group (the threads that run together; like Dinis's "one NK per warp" in CUDA): with decimal digits
  // neighbouring threads can get different NKs (a range that crosses a power of 10), and a SIMD group would then run
  // several template copies one after the other; the smallest NK of the group is always safe (fewer rounds precomputed)
  nk = simd_min(nk);
  for(int i = 0;i < 16;i++)
    tail[i] = job->tail[i];
  write_nonce(job,crc_table,tail,params->first + start);
  switch(nk)
  {
    case  0: metal_fast_loop< 0>(job,crc_table,tail,params->first,start,end,mask,n_hits,hits); break;
    case  1: metal_fast_loop< 1>(job,crc_table,tail,params->first,start,end,mask,n_hits,hits); break;
    case  2: metal_fast_loop< 2>(job,crc_table,tail,params->first,start,end,mask,n_hits,hits); break;
    case  3: metal_fast_loop< 3>(job,crc_table,tail,params->first,start,end,mask,n_hits,hits); break;
    case  4: metal_fast_loop< 4>(job,crc_table,tail,params->first,start,end,mask,n_hits,hits); break;
    case  5: metal_fast_loop< 5>(job,crc_table,tail,params->first,start,end,mask,n_hits,hits); break;
    case  6: metal_fast_loop< 6>(job,crc_table,tail,params->first,start,end,mask,n_hits,hits); break;
    case  7: metal_fast_loop< 7>(job,crc_table,tail,params->first,start,end,mask,n_hits,hits); break;
    case  8: metal_fast_loop< 8>(job,crc_table,tail,params->first,start,end,mask,n_hits,hits); break;
    case  9: metal_fast_loop< 9>(job,crc_table,tail,params->first,start,end,mask,n_hits,hits); break;
    case 10: metal_fast_loop<10>(job,crc_table,tail,params->first,start,end,mask,n_hits,hits); break;
    case 11: metal_fast_loop<11>(job,crc_table,tail,params->first,start,end,mask,n_hits,hits); break;
    case 12: metal_fast_loop<12>(job,crc_table,tail,params->first,start,end,mask,n_hits,hits); break;
    case 13: metal_fast_loop<13>(job,crc_table,tail,params->first,start,end,mask,n_hits,hits); break;
    case 14: metal_fast_loop<14>(job,crc_table,tail,params->first,start,end,mask,n_hits,hits); break;
    default: metal_fast_loop<15>(job,crc_table,tail,params->first,start,end,mask,n_hits,hits); break;
  }
}


//
// the search (MTE: generic, like search_cuda_kernel)
//

kernel void metal_search_kernel(constant search_job_t *job       [[buffer(0)]],
                                constant u32_t *crc_table        [[buffer(1)]],
                                constant metal_params_t *params  [[buffer(2)]],
                                device atomic_uint *n_hits       [[buffer(3)]],
                                device u64_t *hits               [[buffer(4)]],
                                uint n                           [[thread_position_in_grid]])
{
  u64_t start = (u64_t)n * (u64_t)params->per_thread,end;
  u32_t tail[MAX_TAIL_CHUNKS * 16],hash[5],mask = hit_mask(job->zero_bits);

  if(start >= params->count)
    return; // the last threadgroup may have threads with nothing to do
  end = start + (u64_t)params->per_thread;
  if(end > params->count)
    end = params->count;
  for(int i = 0;i < 16 * job->n_tail_chunks;i++)
    tail[i] = job->tail[i];
  write_nonce(job,crc_table,tail,params->first + start);
  for(u64_t k = start;k < end;k++)
  {
    for(int i = 0;i < 5;i++)
      hash[i] = job->midstate[i];
    for(int c = 0;c < job->n_tail_chunks;c++)
      sha1_update_metal(&tail[16 * c],hash);
    if((hash[4] & mask) == 0u)
    {
      u32_t idx = atomic_fetch_add_explicit(n_hits,1u,memory_order_relaxed);
      if(idx < METAL_MAX_HITS)
        hits[idx] = params->first + k;
    }
    next_nonce(job,crc_table,tail);
  }
}
