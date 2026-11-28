//
// AAD_A1 --- Group 2: SHA1 hardware instruction engines (optional), one core: x86 SHA-NI and ARM SHA1 (crypto extension)
//
//   x86 (SHA-NI):        shani, shani_x2, shani_x4, omp_shani, omp_hybrid
//   ARM (crypto ext.):   armsha, armsha_x2, armsha_x4, armsha_x8, omp_armsha
//
// follows the engine interface of aad_search.h (search_engine_t):
//   searches the counters first .. first+count-1, stores up to max_hits winning counters, returns the number of hits
//
// the instructions (compiler intrinsics, SA); the SHA1 state lives in a 128-bit register abcd = (A,B,C,D) plus E;
// message words W[t] are stored 4 per register (W[g] = words 4g .. 4g+3); one instruction does 4 rounds
//
//                        x86 SHA-NI                                ARM SHA1
//   4 rounds             _mm_sha1rnds4_epu32(abcd,x,F)             vsha1cq/vsha1pq/vsha1mq_u32(abcd,e,w+K)
//                        F = round function 0..3, K built in       c: rounds 0-19, p: 20-39 and 60-79, m: 40-59;
//                        x = W with E added to its first word      the constant K is added to W by us
//   E of the next group  _mm_sha1nexte_epu32(prev,w): ROTATE(A of   vsha1h_u32(A): ROTATE(A,30), a plain 32-bit value
//                        prev,30) added to w (vector)
//   schedule             W[g] = msg2(msg1(W[g-4],W[g-3]) ^ W[g-2],  W[g] = su1(su0(W[g-4],W[g-3],W[g-2]),W[g-1])
//                               W[g-1])
//   lanes                A and W[4g] in the TOP lane (lane 3)      natural order: A and W[4g] in lane 0
//
//   in both, the E of group g is ROTATE(A,30) of the state BEFORE group g-1 (4 rounds earlier); the engine code below
//   is written once with the HW_* step macros, which are defined per processor (SI)
//
// SB: N attempts in flight per core (x86: N = 1, 2, 4; ARM: also 8, it has 32 vector registers): every 4-round
//     instruction needs the result of the previous one (a long chain of dependent instructions), so N independent
//     attempts, interleaved instruction by instruction, fill the waiting time; lane l searches its own counter range
//
// SC: skipping work (fast path, 1 tail chunk):
//   SC1 rounds 0-7 use only words 0-7; when every byte that changes (nonce digits, CRC) is at tail offset >= 32,
//       these 2 groups are computed ONCE per piece of counters in which words 0-7 stay the same
//       (digits are least significant last, so a piece = radix^(number of digits at offset >= 32) counters;
//       the whole range if the nonce starts at offset >= 32)
//   SC2 only hash[4] decides a hit, and hash[4] = midstate[4] + ROTATE(A after 76 rounds,30): the last group
//       (rounds 76-79) and its message words are skipped
//   otherwise (2+ tail chunks, changing bytes before offset 32, pieces < 64 counters): every round, every attempt (SD)
//
// SE: compiled only if the processor has the instructions, like the AVX/NEON engines:
//     x86: -march=native defines __SHA__; ARM: __ARM_FEATURE_SHA2 (the ACLE macro that also covers SHA1; Apple M,
//     Raspberry Pi 5: yes; Raspberry Pi 4: no) or the older __ARM_FEATURE_CRYPTO
//
// SF: x86 only: vzeroupper + noinline (see below)
// SG: message words read with 32-bit loads (no store-forwarding stall after next_nonce)
// SH: x86 only: omp_hybrid: all cores, AVX2 on the P-cores and SHA-NI on the E-cores of an Intel hybrid processor
// SI: one engine code for both processors; ARM names differ (armsha*) so result tables say which hardware ran
//
// requires: aad_search.h, aad_engine_simd.h (sort_hits, search_avx2), aad_engine_openmp.h (DEFINE_OMP_ENGINE)
//

#ifndef AAD_ENGINE_SHANI
#define AAD_ENGINE_SHANI

#if defined(__SHA__) && defined(__SSE4_1__)
# define AAD_HW_SHA_X86
# define AAD_HW_SHA
#elif defined(__ARM_NEON) && (defined(__ARM_FEATURE_SHA2) || defined(__ARM_FEATURE_CRYPTO))
# define AAD_HW_SHA_ARM
# define AAD_HW_SHA
#endif

#ifdef AAD_HW_SHA

#define HW_ROTATE(x,n) (((x) << (n)) | ((x) >> (32 - (n))))


//
// SI: the step macros, per processor
//
//   HW_V                      a 128-bit register (state or 4 message words)
//   HW_E                      what a group needs to compute its E (x86: the state before the previous group, a
//                             vector; ARM: the E value itself, a 32-bit word)
//   HW_LOAD4(p)               4 message words p[0..3] (SG: four 32-bit loads)
//   HW_ABCD(h)                the state register from h[0..3]
//   HW_GROUP0(abcd,save,w,e)  group 0 (rounds 0-3), E = e (the midstate E)
//   HW_GROUP(abcd,save,w,F)   one more group with round function F (0..3)
//   HW_MSG1(a,b), HW_XOR      first half of the schedule (msg1 / su0 without its third operand: su0 is linear in it)
//   HW_SCHED3(a,b,c)          HW_MSG1(a,b) ^ c
//   HW_MSG2(x,d)              second half of the schedule
//   HW_A(abcd)                A, as a 32-bit word
//   HW_FINAL(abcd,abcd0,save,e0,h)  the end of the 80 rounds: h = new state (+ the old one)
//

#ifdef AAD_HW_SHA_X86

#include <immintrin.h>

// SF: the SHA instructions exist only in the legacy SSE encoding (no VEX/AVX form); if the upper halves of the 256-bit
//     AVX registers hold data (the compiler uses them elsewhere with -march=native), every legacy SSE instruction
//     pays a big penalty on Intel (measured: ~100x slower, 3.8 us per attempt); vzeroupper clears them before the
//     SHA-NI loops, and the functions with those loops are never inlined (inlined into a caller that uses AVX, e.g.
//     main() after load_file(), the compiler mixed both inside the loop: the slow case we measured)
#ifdef __AVX__
# define HW_CLEAN_UPPER() _mm256_zeroupper()
#else
# define HW_CLEAN_UPPER() do { } while(0)
#endif

typedef __m128i HW_V;
typedef __m128i HW_E;
#define HW_V_ZERO _mm_setzero_si128()
#define HW_E_ZERO _mm_setzero_si128()

// SG: four 32-bit loads, p[0] in lane 3: next_nonce() has just written some of these words with 32-bit stores, and a
//     CPU cannot forward several small stores into one bigger load (store-forwarding stall: the load waits until the
//     stores reach the cache); measured on an E-core (Skymont): shani_x2 14.1 -> 11.1 ns per attempt (P-core: same)
#define HW_LOAD4(p) _mm_set_epi32((int)(p)[0],(int)(p)[1],(int)(p)[2],(int)(p)[3])
#define HW_ABCD(h)  _mm_set_epi32((int)(h)[0],(int)(h)[1],(int)(h)[2],(int)(h)[3])

#define HW_GROUP0(abcd,save,w,e)                                                                               \
  do                                                                                                           \
  {                                                                                                            \
    save = abcd;                                                                                               \
    abcd = _mm_sha1rnds4_epu32(abcd,_mm_add_epi32(_mm_set_epi32((int)(e),0,0,0),w),0);                        \
  }                                                                                                            \
  while(0)

#define HW_GROUP(abcd,save,w,F)                                                                                \
  do                                                                                                           \
  {                                                                                                            \
    __m128i e_ = _mm_sha1nexte_epu32(save,w);                                                                  \
    save = abcd;                                                                                               \
    abcd = _mm_sha1rnds4_epu32(abcd,e_,F);                                                                     \
  }                                                                                                            \
  while(0)

#define HW_MSG1(a,b)     _mm_sha1msg1_epu32(a,b)
#define HW_XOR(a,b)      _mm_xor_si128(a,b)
#define HW_SCHED3(a,b,c) _mm_xor_si128(_mm_sha1msg1_epu32(a,b),c)
#define HW_MSG2(x,d)     _mm_sha1msg2_epu32(x,d)
#define HW_A(abcd)       ((u32_t)_mm_extract_epi32(abcd,3))

#define HW_FINAL(abcd,abcd0,save,e0,h)                                                                         \
  do                                                                                                           \
  {                                                                                                            \
    __m128i e_ = _mm_sha1nexte_epu32(save,_mm_set_epi32((int)(e0),0,0,0)); /* E after 80 rounds + the old E */ \
    __m128i s_ = _mm_add_epi32(abcd,abcd0);                                                                    \
    (h)[0] = (u32_t)_mm_extract_epi32(s_,3);                                                                   \
    (h)[1] = (u32_t)_mm_extract_epi32(s_,2);                                                                   \
    (h)[2] = (u32_t)_mm_extract_epi32(s_,1);                                                                   \
    (h)[3] = (u32_t)_mm_extract_epi32(s_,0);                                                                   \
    (h)[4] = (u32_t)_mm_extract_epi32(e_,3);                                                                   \
  }                                                                                                            \
  while(0)

#endif // AAD_HW_SHA_X86


#ifdef AAD_HW_SHA_ARM

#include <arm_neon.h>

#define HW_CLEAN_UPPER() do { } while(0) // (no AVX on ARM)

typedef uint32x4_t HW_V;
typedef u32_t HW_E;
#define HW_V_ZERO vdupq_n_u32(0u)
#define HW_E_ZERO 0u

// SG: the same four 32-bit loads as on x86 (natural order: p[0] in lane 0)
#define HW_LOAD4(p) ((uint32x4_t){ (p)[0],(p)[1],(p)[2],(p)[3] })
#define HW_ABCD(h)  ((uint32x4_t){ (h)[0],(h)[1],(h)[2],(h)[3] })

// the 4 round functions with their constant K (added to the message words before the instruction)
#define HW_RND_0(abcd,e,w) vsha1cq_u32(abcd,e,vaddq_u32(w,vdupq_n_u32(0x5A827999u))) // rounds  0-19: choose
#define HW_RND_1(abcd,e,w) vsha1pq_u32(abcd,e,vaddq_u32(w,vdupq_n_u32(0x6ED9EBA1u))) // rounds 20-39: parity
#define HW_RND_2(abcd,e,w) vsha1mq_u32(abcd,e,vaddq_u32(w,vdupq_n_u32(0x8F1BBCDCu))) // rounds 40-59: majority
#define HW_RND_3(abcd,e,w) vsha1pq_u32(abcd,e,vaddq_u32(w,vdupq_n_u32(0xCA62C1D6u))) // rounds 60-79: parity

// save = the E of this group; it becomes ROTATE(A,30) of the state before this group = the E of the next one
#define HW_GROUP(abcd,save,w,F)                                                                                \
  do                                                                                                           \
  {                                                                                                            \
    u32_t e_ = save;                                                                                           \
    save = vsha1h_u32(vgetq_lane_u32(abcd,0));                                                                 \
    abcd = HW_RND_ ## F(abcd,e_,w);                                                                            \
  }                                                                                                            \
  while(0)

#define HW_GROUP0(abcd,save,w,e)                                                                               \
  do                                                                                                           \
  {                                                                                                            \
    save = (e);                                                                                                \
    HW_GROUP(abcd,save,w,0);                                                                                   \
  }                                                                                                            \
  while(0)

#define HW_MSG1(a,b)     vsha1su0q_u32(a,b,vdupq_n_u32(0u))
#define HW_XOR(a,b)      veorq_u32(a,b)
#define HW_SCHED3(a,b,c) vsha1su0q_u32(a,b,c)
#define HW_MSG2(x,d)     vsha1su1q_u32(x,d)
#define HW_A(abcd)       vgetq_lane_u32(abcd,0)

#define HW_FINAL(abcd,abcd0,save,e0,h)                                                                         \
  do                                                                                                           \
  {                                                                                                            \
    vst1q_u32(h,vaddq_u32(abcd,abcd0));                                                                        \
    (h)[4] = (e0) + (save); /* save = ROTATE(A after 76 rounds,30) = E after 80 rounds */                      \
  }                                                                                                            \
  while(0)

#endif // AAD_HW_SHA_ARM


// message words of group g (g >= 4), in a ring of 4 registers: slot g & 3 still holds W[g-4], read before it is replaced
#define HW_SCHEDULE(w,g) \
  (w)[(g) & 3] = HW_MSG2(HW_SCHED3((w)[((g) - 4) & 3],(w)[((g) - 3) & 3],(w)[((g) - 2) & 3]),(w)[((g) - 1) & 3])


//
// hwsha_update(): the same as sha1_update() (one 64-byte chunk, all 80 rounds), with the SHA1 instructions
//

__attribute__((unused))
static inline void hwsha_update(const u32_t *chunk,u32_t *hash)
{
  HW_V abcd = HW_ABCD(hash),abcd0 = abcd;
  HW_E save;
  HW_V w[4];

  w[0] = HW_LOAD4(&chunk[0]);
  w[1] = HW_LOAD4(&chunk[4]);
  w[2] = HW_LOAD4(&chunk[8]);
  w[3] = HW_LOAD4(&chunk[12]);
  HW_GROUP0(abcd,save,w[0],hash[4]);
  HW_GROUP(abcd,save,w[1],0);
  HW_GROUP(abcd,save,w[2],0);
  HW_GROUP(abcd,save,w[3],0);
#define HW_G(g,F) HW_SCHEDULE(w,g); HW_GROUP(abcd,save,w[(g) & 3],F)
  HW_G( 4,0);
  HW_G( 5,1); HW_G( 6,1); HW_G( 7,1); HW_G( 8,1); HW_G( 9,1);
  HW_G(10,2); HW_G(11,2); HW_G(12,2); HW_G(13,2); HW_G(14,2);
  HW_G(15,3); HW_G(16,3); HW_G(17,3); HW_G(18,3); HW_G(19,3);
#undef HW_G
  HW_FINAL(abcd,abcd0,save,hash[4],hash);
}


//
// SD: the generic engine (any job): one attempt at a time, every round
//

__attribute__((unused,noinline)) // SF: never inlined into code that uses 256-bit AVX
static int search_hwsha_generic(const search_job_t *job,u64_t first,u64_t count,u64_t *hits,int max_hits)
{
  u32_t tail[MAX_TAIL_CHUNKS * 16];
  u32_t hash[5];
  u32_t mask = hit_mask(job->zero_bits);
  int n_hits = 0;

  for(int i = 0;i < 16 * job->n_tail_chunks;i++)
    tail[i] = job->tail[i];
  write_nonce(job,tail,first);
  HW_CLEAN_UPPER(); // SF
  for(u64_t k = 0;k < count;k++)
  {
    for(int i = 0;i < 5;i++)
      hash[i] = job->midstate[i];
    for(int c = 0;c < job->n_tail_chunks;c++)
      hwsha_update(&tail[16 * c],hash);
    if((hash[4] & mask) == 0u)
    {
      if(n_hits < max_hits)
        hits[n_hits] = first + k;
      n_hits++;
    }
    next_nonce(job,tail);
  }
  return n_hits;
}


//
// SC1: piece size for the fast path, or 0 if the fast path cannot be used
//   *whole = 1 when nothing before offset 32 ever changes (one piece = the whole range)
//

#define HW_MIN_PIECE 64

__attribute__((unused))
static u64_t hwsha_piece(const search_job_t *job,int *whole)
{
  u64_t piece = 1;

  *whole = 0;
  if(job->n_tail_chunks != 1 || (job->crc_pos >= 0 && job->crc_pos < 32) || job->nonce_pos + job->nonce_len <= 32)
    return 0;
  if(job->nonce_pos >= 32)
  {
    *whole = 1;
    return 1;
  }
  for(int i = 32 - job->nonce_pos;i < job->nonce_len;i++) // the digits at offset >= 32
  {
    if(piece > (1ull << 56))
    {
      *whole = 1; // bigger than any range we search: the same as one piece
      return 1;
    }
    piece *= (u64_t)job->radix;
  }
  return (piece >= HW_MIN_PIECE) ? piece : 0;
}


//
// DEFINE_HW_FAST(NAME,N): the fast path (SC) with N attempts in flight (SB)
//
//   lane l searches first + l*per .. first + (l+1)*per - 1 (per = count / N); the count % N leftover counters go to
//   the 1-lane fast path (search_hwsha_fast1), so every engine handles any range
//   per lane: its own tail, its own copy of the precomputed state (pre_*), and the counter where its next piece starts
//

#define DEFINE_HW_FAST(NAME,N)                                                                                  \
__attribute__((unused,noinline)) /* SF: never inlined into code that uses 256-bit AVX */                       \
static int NAME(const search_job_t *job,u64_t first,u64_t count,u64_t *hits,int max_hits,u64_t piece,int whole) \
{                                                                                                               \
  u32_t tail[N][16];                                                                                            \
  HW_V pre_abcd[N],pre_w0[N],pre_w1[N],pre_m01[N];                                                              \
  HW_E pre_save[N];                                                                                             \
  HW_V abcd[N],w[N][4];                                                                                         \
  HW_E save[N];                                                                                                 \
  u64_t ctr[N],next_piece[N],per = count / (u64_t)(N);                                                          \
  const HW_V abcd_mid = HW_ABCD(job->midstate);                                                                 \
  u32_t mask = hit_mask(job->zero_bits);                                                                        \
  int n_hits = 0;                                                                                               \
                                                                                                                \
  for(int l = 0;l < (N);l++)                                                                                    \
  {                                                                                                             \
    for(int i = 0;i < 16;i++)                                                                                   \
      tail[l][i] = job->tail[i];                                                                                \
    ctr[l] = first + (u64_t)l * per;                                                                            \
    write_nonce(job,tail[l],ctr[l]);                                                                            \
    next_piece[l] = ctr[l]; /* = "precompute now", in the first attempt */                                      \
    pre_abcd[l] = pre_w0[l] = pre_w1[l] = pre_m01[l] = HW_V_ZERO; /* (for the compiler) */                      \
    pre_save[l] = HW_E_ZERO;                                                                                    \
  }                                                                                                             \
  HW_CLEAN_UPPER(); /* SF */                                                                                    \
  for(u64_t k = 0;k < per;k++)                                                                                  \
  {                                                                                                             \
    for(int l = 0;l < (N);l++)                                                                                  \
      if(ctr[l] == next_piece[l])                                                                               \
      { /* SC1: words 0-7 just changed (or first attempt): groups 0 and 1 again */                              \
        HW_V a = abcd_mid;                                                                                      \
        HW_E s;                                                                                                 \
        pre_w0[l] = HW_LOAD4(&tail[l][0]);                                                                      \
        pre_w1[l] = HW_LOAD4(&tail[l][4]);                                                                      \
        HW_GROUP0(a,s,pre_w0[l],job->midstate[4]);                                                              \
        HW_GROUP(a,s,pre_w1[l],0);                                                                              \
        pre_abcd[l] = a;                                                                                        \
        pre_save[l] = s;                                                                                        \
        pre_m01[l] = HW_MSG1(pre_w0[l],pre_w1[l]);                                                              \
        next_piece[l] = whole ? ~(u64_t)0 : (ctr[l] / piece + 1u) * piece;                                      \
      }                                                                                                         \
    /* groups 2..18 for every lane, interleaved: the inner loops over l are unrolled by the compiler */         \
    for(int l = 0;l < (N);l++)                                                                                  \
    {                                                                                                           \
      abcd[l] = pre_abcd[l];                                                                                    \
      save[l] = pre_save[l];                                                                                    \
      w[l][1] = pre_w1[l];                                                                                      \
      w[l][2] = HW_LOAD4(&tail[l][8]);                                                                          \
      w[l][3] = HW_LOAD4(&tail[l][12]);                                                                         \
    }                                                                                                           \
    for(int l = 0;l < (N);l++) HW_GROUP(abcd[l],save[l],w[l][2],0);                                             \
    for(int l = 0;l < (N);l++) HW_GROUP(abcd[l],save[l],w[l][3],0);                                             \
    for(int l = 0;l < (N);l++)                                                                                  \
    { /* group 4: the msg1 part of W[0],W[1] is constant in the piece */                                        \
      w[l][0] = HW_MSG2(HW_XOR(pre_m01[l],w[l][2]),w[l][3]);                                                    \
      HW_GROUP(abcd[l],save[l],w[l][0],0);                                                                      \
    }                                                                                                           \
    HW_LANES_G(N, 5,1) HW_LANES_G(N, 6,1) HW_LANES_G(N, 7,1) HW_LANES_G(N, 8,1) HW_LANES_G(N, 9,1)              \
    HW_LANES_G(N,10,2) HW_LANES_G(N,11,2) HW_LANES_G(N,12,2) HW_LANES_G(N,13,2) HW_LANES_G(N,14,2)              \
    HW_LANES_G(N,15,3) HW_LANES_G(N,16,3) HW_LANES_G(N,17,3) HW_LANES_G(N,18,3)                                 \
    /* SC2: hash[4] = midstate[4] + ROTATE(A after 76 rounds,30); group 19 is not needed */                     \
    for(int l = 0;l < (N);l++)                                                                                  \
    {                                                                                                           \
      u32_t a76 = HW_A(abcd[l]);                                                                                \
      if(((job->midstate[4] + HW_ROTATE(a76,30)) & mask) == 0u)                                                 \
      {                                                                                                         \
        if(n_hits < max_hits)                                                                                   \
          hits[n_hits] = ctr[l];                                                                                \
        n_hits++;                                                                                               \
      }                                                                                                         \
      next_nonce(job,tail[l]);                                                                                  \
      ctr[l]++;                                                                                                 \
    }                                                                                                           \
  }                                                                                                             \
  /* leftover counters (count % N): the 1-lane version */                                                       \
  if((N) > 1 && count > (u64_t)(N) * per)                                                                       \
  {                                                                                                             \
    int room = (n_hits < max_hits) ? max_hits - n_hits : 0;                                                     \
    n_hits += search_hwsha_fast1(job,first + (u64_t)(N) * per,count - (u64_t)(N) * per,                         \
                                 hits + (max_hits - room),room,piece,whole);                                    \
  }                                                                                                             \
  return n_hits;                                                                                                \
}

#define HW_LANES_G(N,g,F)                                                                                       \
  for(int l = 0;l < (N);l++)                                                                                    \
  {                                                                                                             \
    HW_SCHEDULE(w[l],g);                                                                                        \
    HW_GROUP(abcd[l],save[l],w[l][(g) & 3],F);                                                                  \
  }

static int search_hwsha_fast1(const search_job_t *job,u64_t first,u64_t count,u64_t *hits,int max_hits,u64_t piece,int whole);
DEFINE_HW_FAST(search_hwsha_fast1,1)
DEFINE_HW_FAST(search_hwsha_fast2,2)
DEFINE_HW_FAST(search_hwsha_fast4,4)
#ifdef AAD_HW_SHA_ARM
DEFINE_HW_FAST(search_hwsha_fast8,8)
#endif

#define DEFINE_HW_ENGINE(NAME,FAST)                                                                             \
__attribute__((unused))                                                                                         \
static int search_ ## NAME(const search_job_t *job,u64_t first,u64_t count,u64_t *hits,int max_hits)            \
{                                                                                                               \
  int whole,n_hits;                                                                                             \
  u64_t piece = hwsha_piece(job,&whole);                                                                        \
  if(piece == 0)                                                                                                \
    return search_hwsha_generic(job,first,count,hits,max_hits); /* SD */                                       \
  n_hits = FAST(job,first,count,hits,max_hits,piece,whole);                                                     \
  sort_hits(hits,(n_hits < max_hits) ? n_hits : max_hits); /* lanes find hits out of order */                   \
  return n_hits;                                                                                                \
}


//
// the engines (SI: x86 and ARM names differ)
//

#ifdef AAD_HW_SHA_X86

DEFINE_HW_ENGINE(shani,search_hwsha_fast1)
DEFINE_HW_ENGINE(shani_x2,search_hwsha_fast2)
DEFINE_HW_ENGINE(shani_x4,search_hwsha_fast4)

// omp_shani = all cores x SHA-NI (the inner engine is the best one measured on the Core Ultra 7 255H, see PROGRESS.md)
#ifdef _OPENMP
DEFINE_OMP_ENGINE(omp_shani,search_shani_x2)
#endif


//
// SH: omp_hybrid = all cores, each OpenMP piece (OMP_PIECE counters, ~1 ms) runs the best engine for the core it is on:
//     on an Intel hybrid processor the P-cores are faster with AVX2 and the E-cores with SHA-NI (Core Ultra 7 255H,
//     GZIP: P-core avx2 3.5e9 vs shani_x2 2.3e9, E-core avx2 2.3e9 vs shani_x2 5.4e9 attempts/min)
//     core type: CPUID leaf 0x1A, EAX bits 31..24 (0x40 = P-core "Core", 0x20 = E-core "Atom"), valid only when
//     CPUID leaf 7 says the processor is hybrid (EDX bit 15); on any other processor every core counts as "not a
//     P-core", so omp_hybrid = omp_shani; a thread that moves to another core inside a piece only loses speed
//

#if defined(_OPENMP) && defined(__AVX2__)

#include <cpuid.h>

__attribute__((unused))
static int shani_on_p_core(void)
{
  static int hybrid = -1; // -1: not checked yet (the same answer for every thread, so a race is harmless)
  unsigned int a,b,c,d;

  if(hybrid < 0)
    hybrid = (__get_cpuid_max(0,NULL) >= 0x1Au && __get_cpuid_count(7,0,&a,&b,&c,&d) && ((d >> 15) & 1u)) ? 1 : 0;
  if(!hybrid)
    return 0;
  __cpuid_count(0x1A,0,a,b,c,d);
  return (a >> 24) == 0x40u;
}

__attribute__((unused))
static int search_hybrid_piece(const search_job_t *job,u64_t first,u64_t count,u64_t *hits,int max_hits)
{
  return shani_on_p_core() ? search_avx2(job,first,count,hits,max_hits) : search_shani_x2(job,first,count,hits,max_hits);
}

DEFINE_OMP_ENGINE(omp_hybrid,search_hybrid_piece)

#endif

#endif // AAD_HW_SHA_X86


#ifdef AAD_HW_SHA_ARM

DEFINE_HW_ENGINE(armsha,search_hwsha_fast1)
DEFINE_HW_ENGINE(armsha_x2,search_hwsha_fast2)
DEFINE_HW_ENGINE(armsha_x4,search_hwsha_fast4)
DEFINE_HW_ENGINE(armsha_x8,search_hwsha_fast8)

// omp_armsha = all cores x armsha_x8 (best N on the Apple M5, 2026-11-26: fastest on 1 core for PPM/PNG/GZIP, tied with x4 on all cores)
#ifdef _OPENMP
DEFINE_OMP_ENGINE(omp_armsha,search_armsha_x8)
#endif

#endif // AAD_HW_SHA_ARM

#endif // AAD_HW_SHA

#endif
