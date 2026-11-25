//
// AAD_A1 --- Group 2: SHA-NI engines (optional): the x86 SHA1 instructions, one core
//
// follows the engine interface of aad_search.h (search_engine_t):
//   searches the counters first .. first+count-1, stores up to max_hits winning counters, returns the number of hits
//
// the instructions (compiler intrinsics, SA1); the SHA1 state lives in two 128-bit registers:
//   abcd = (A,B,C,D) with A in the TOP lane (lane 3), e = (E,0,0,0) with E in lane 3; message words W[t] are also
//   stored 4 per register, the first one in lane 3
//   _mm_sha1rnds4_epu32(abcd,x,F)  4 rounds with round function F (0: rounds 0-19, 1: 20-39, 2: 40-59, 3: 60-79);
//                                  x = the 4 message words with E already added to the first one
//   _mm_sha1nexte_epu32(prev,w)    w + (ROTATE(A of prev,30) in lane 3): the E of the next group of 4 rounds is
//                                  ROTATE(A,30) of the state 4 rounds EARLIER (prev = state before the previous group)
//   _mm_sha1msg1/msg2_epu32        message schedule, 4 words at a time:
//                                  W[g] = msg2(msg1(W[g-4],W[g-3]) ^ W[g-2],W[g-1])   (W[g] = words 4g .. 4g+3)
//
// SB: N attempts in flight per core (N = 1, 2, 4: shani, shani_x2, shani_x4): every sha1rnds4 needs the result of the
//     previous one (a long chain of dependent instructions), so N independent attempts, interleaved instruction by
//     instruction, fill the waiting time; lane l searches its own counter range (like the SIMD engines)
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
// SE: compiled only if the processor has SHA-NI (-march=native defines __SHA__), like the AVX engines
//
// SG: message words read with 32-bit loads (no store-forwarding stall after next_nonce)
// SH: omp_hybrid: all cores, AVX2 on the P-cores and SHA-NI on the E-cores of an Intel hybrid processor
//
// requires: aad_search.h, aad_engine_simd.h (sort_hits, search_avx2), aad_engine_openmp.h (DEFINE_OMP_ENGINE)
//

#ifndef AAD_ENGINE_SHANI
#define AAD_ENGINE_SHANI

#if defined(__SHA__) && defined(__SSE4_1__)

#include <immintrin.h>

// SF: the SHA instructions exist only in the legacy SSE encoding (no VEX/AVX form); if the upper halves of the 256-bit
//     AVX registers hold data (the compiler uses them elsewhere with -march=native), every legacy SSE instruction
//     pays a big penalty on Intel (measured: ~100x slower, 3.8 us per attempt); vzeroupper clears them before the
//     SHA-NI loops, and the functions with those loops are never inlined (inlined into a caller that uses AVX, e.g.
//     main() after load_file(), the compiler mixed both inside the loop: the slow case we measured)
#ifdef __AVX__
# define SHANI_CLEAN_UPPER() _mm256_zeroupper()
#else
# define SHANI_CLEAN_UPPER() do { } while(0)
#endif

#define SHANI_ROTATE(x,n) (((x) << (n)) | ((x) >> (32 - (n))))

// SG: 4 consecutive message words p[0..3], p[0] in lane 3, read as FOUR 32-bit loads (not one 128-bit load):
//     next_nonce() has just written some of these words with 32-bit stores, and a CPU cannot forward several small
//     stores into one bigger load (store-forwarding stall: the load waits until the stores reach the cache);
//     measured on an E-core (Skymont): shani_x2 14.1 -> 11.1 ns per attempt (no change on a P-core)
#define SHANI_LOAD4(p) _mm_set_epi32((int)(p)[0],(int)(p)[1],(int)(p)[2],(int)(p)[3])

// one group of 4 rounds; save = state before the previous group (for sha1nexte), then becomes the state before this one
#define SHANI_GROUP(abcd,save,w,F)                                                                             \
  do                                                                                                           \
  {                                                                                                            \
    __m128i e_ = _mm_sha1nexte_epu32(save,w);                                                                  \
    save = abcd;                                                                                               \
    abcd = _mm_sha1rnds4_epu32(abcd,e_,F);                                                                     \
  }                                                                                                            \
  while(0)

// message words of group g (g >= 4), in a ring of 4 registers: slot g & 3 still holds W[g-4], read before it is replaced
#define SHANI_SCHEDULE(w,g) \
  (w)[(g) & 3] = _mm_sha1msg2_epu32(_mm_xor_si128(_mm_sha1msg1_epu32((w)[((g) - 4) & 3],(w)[((g) - 3) & 3]),(w)[((g) - 2) & 3]),(w)[((g) - 1) & 3])


//
// shani_update(): the same as sha1_update() (one 64-byte chunk, all 80 rounds), with SHA-NI
//

__attribute__((unused))
static inline void shani_update(const u32_t *chunk,u32_t *hash)
{
  __m128i abcd = _mm_set_epi32((int)hash[0],(int)hash[1],(int)hash[2],(int)hash[3]),abcd0 = abcd,save;
  __m128i e0 = _mm_set_epi32((int)hash[4],0,0,0);
  __m128i w[4];

  w[0] = SHANI_LOAD4(&chunk[0]);
  w[1] = SHANI_LOAD4(&chunk[4]);
  w[2] = SHANI_LOAD4(&chunk[8]);
  w[3] = SHANI_LOAD4(&chunk[12]);
  save = abcd;                                                   // group 0: E comes from the state itself
  abcd = _mm_sha1rnds4_epu32(abcd,_mm_add_epi32(e0,w[0]),0);
  SHANI_GROUP(abcd,save,w[1],0);
  SHANI_GROUP(abcd,save,w[2],0);
  SHANI_GROUP(abcd,save,w[3],0);
#define SHANI_G(g,F) SHANI_SCHEDULE(w,g); SHANI_GROUP(abcd,save,w[(g) & 3],F)
  SHANI_G( 4,0);
  SHANI_G( 5,1); SHANI_G( 6,1); SHANI_G( 7,1); SHANI_G( 8,1); SHANI_G( 9,1);
  SHANI_G(10,2); SHANI_G(11,2); SHANI_G(12,2); SHANI_G(13,2); SHANI_G(14,2);
  SHANI_G(15,3); SHANI_G(16,3); SHANI_G(17,3); SHANI_G(18,3); SHANI_G(19,3);
#undef SHANI_G
  e0 = _mm_sha1nexte_epu32(save,e0);                             // E after 80 rounds (+ the old E)
  abcd = _mm_add_epi32(abcd,abcd0);
  hash[0] = (u32_t)_mm_extract_epi32(abcd,3);
  hash[1] = (u32_t)_mm_extract_epi32(abcd,2);
  hash[2] = (u32_t)_mm_extract_epi32(abcd,1);
  hash[3] = (u32_t)_mm_extract_epi32(abcd,0);
  hash[4] = (u32_t)_mm_extract_epi32(e0,3);
}


//
// SD: the generic engine (any job): one attempt at a time, every round
//

__attribute__((unused,noinline)) // SF: never inlined into code that uses 256-bit AVX
static int search_shani_generic(const search_job_t *job,u64_t first,u64_t count,u64_t *hits,int max_hits)
{
  u32_t tail[MAX_TAIL_CHUNKS * 16];
  u32_t hash[5];
  u32_t mask = hit_mask(job->zero_bits);
  int n_hits = 0;

  for(int i = 0;i < 16 * job->n_tail_chunks;i++)
    tail[i] = job->tail[i];
  write_nonce(job,tail,first);
  SHANI_CLEAN_UPPER(); // SF
  for(u64_t k = 0;k < count;k++)
  {
    for(int i = 0;i < 5;i++)
      hash[i] = job->midstate[i];
    for(int c = 0;c < job->n_tail_chunks;c++)
      shani_update(&tail[16 * c],hash);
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

#define SHANI_MIN_PIECE 64

__attribute__((unused))
static u64_t shani_piece(const search_job_t *job,int *whole)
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
  return (piece >= SHANI_MIN_PIECE) ? piece : 0;
}


//
// DEFINE_SHANI_ENGINE(NAME,N): search_NAME() with N attempts in flight (SB) and the fast path (SC)
//
//   lane l searches first + l*per .. first + (l+1)*per - 1 (per = count / N); the count % N leftover counters go to
//   the 1-lane fast path (search_shani_fast1), so every engine handles any range
//   per lane: its own tail, its own copy of the precomputed state (pre_*), and the counter where its next piece starts
//

#define DEFINE_SHANI_FAST(NAME,N)                                                                               \
__attribute__((unused,noinline)) /* SF: never inlined into code that uses 256-bit AVX */                       \
static int NAME(const search_job_t *job,u64_t first,u64_t count,u64_t *hits,int max_hits,u64_t piece,int whole) \
{                                                                                                               \
  u32_t tail[N][16];                                                                                            \
  __m128i pre_abcd[N],pre_save[N],pre_w0[N],pre_w1[N],pre_m01[N];                                               \
  __m128i abcd[N],save[N],w[N][4];                                                                              \
  u64_t ctr[N],next_piece[N],per = count / (u64_t)(N);                                                          \
  const __m128i abcd_mid = _mm_set_epi32((int)job->midstate[0],(int)job->midstate[1],                           \
                                         (int)job->midstate[2],(int)job->midstate[3]);                          \
  const __m128i e_mid = _mm_set_epi32((int)job->midstate[4],0,0,0);                                             \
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
    pre_abcd[l] = pre_save[l] = pre_w0[l] = pre_w1[l] = pre_m01[l] = _mm_setzero_si128(); /* (for the compiler) */ \
  }                                                                                                             \
  SHANI_CLEAN_UPPER(); /* SF */                                                                                \
  for(u64_t k = 0;k < per;k++)                                                                                  \
  {                                                                                                             \
    for(int l = 0;l < (N);l++)                                                                                  \
      if(ctr[l] == next_piece[l])                                                                               \
      { /* SC1: words 0-7 just changed (or first attempt): groups 0 and 1 again */                              \
        __m128i a = abcd_mid,s = abcd_mid;                                                                      \
        pre_w0[l] = SHANI_LOAD4(&tail[l][0]);                                                                   \
        pre_w1[l] = SHANI_LOAD4(&tail[l][4]);                                                                   \
        a = _mm_sha1rnds4_epu32(a,_mm_add_epi32(e_mid,pre_w0[l]),0);                                            \
        SHANI_GROUP(a,s,pre_w1[l],0);                                                                           \
        pre_abcd[l] = a;                                                                                        \
        pre_save[l] = s;                                                                                        \
        pre_m01[l] = _mm_sha1msg1_epu32(pre_w0[l],pre_w1[l]);                                                   \
        next_piece[l] = whole ? ~(u64_t)0 : (ctr[l] / piece + 1u) * piece;                                      \
      }                                                                                                         \
    /* groups 2..18 for every lane, interleaved: the inner loops over l are unrolled by the compiler */         \
    for(int l = 0;l < (N);l++)                                                                                  \
    {                                                                                                           \
      abcd[l] = pre_abcd[l];                                                                                    \
      save[l] = pre_save[l];                                                                                    \
      w[l][1] = pre_w1[l];                                                                                      \
      w[l][2] = SHANI_LOAD4(&tail[l][8]);                                                                       \
      w[l][3] = SHANI_LOAD4(&tail[l][12]);                                                                      \
    }                                                                                                           \
    for(int l = 0;l < (N);l++) SHANI_GROUP(abcd[l],save[l],w[l][2],0);                                          \
    for(int l = 0;l < (N);l++) SHANI_GROUP(abcd[l],save[l],w[l][3],0);                                          \
    for(int l = 0;l < (N);l++)                                                                                  \
    { /* group 4: msg1(W0,W1) is constant in the piece */                                                       \
      w[l][0] = _mm_sha1msg2_epu32(_mm_xor_si128(pre_m01[l],w[l][2]),w[l][3]);                                  \
      SHANI_GROUP(abcd[l],save[l],w[l][0],0);                                                                   \
    }                                                                                                           \
    SHANI_LANES_G(N, 5,1) SHANI_LANES_G(N, 6,1) SHANI_LANES_G(N, 7,1) SHANI_LANES_G(N, 8,1) SHANI_LANES_G(N, 9,1) \
    SHANI_LANES_G(N,10,2) SHANI_LANES_G(N,11,2) SHANI_LANES_G(N,12,2) SHANI_LANES_G(N,13,2) SHANI_LANES_G(N,14,2) \
    SHANI_LANES_G(N,15,3) SHANI_LANES_G(N,16,3) SHANI_LANES_G(N,17,3) SHANI_LANES_G(N,18,3)                      \
    /* SC2: hash[4] = midstate[4] + ROTATE(A after 76 rounds,30); group 19 is not needed */                     \
    for(int l = 0;l < (N);l++)                                                                                  \
    {                                                                                                           \
      u32_t a76 = (u32_t)_mm_extract_epi32(abcd[l],3);                                                          \
      if(((job->midstate[4] + SHANI_ROTATE(a76,30)) & mask) == 0u)                                              \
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
    n_hits += search_shani_fast1(job,first + (u64_t)(N) * per,count - (u64_t)(N) * per,                         \
                                 hits + (max_hits - room),room,piece,whole);                                    \
  }                                                                                                             \
  return n_hits;                                                                                                \
}

#define SHANI_LANES_G(N,g,F)                                                                                    \
  for(int l = 0;l < (N);l++)                                                                                    \
  {                                                                                                             \
    SHANI_SCHEDULE(w[l],g);                                                                                     \
    SHANI_GROUP(abcd[l],save[l],w[l][(g) & 3],F);                                                               \
  }

static int search_shani_fast1(const search_job_t *job,u64_t first,u64_t count,u64_t *hits,int max_hits,u64_t piece,int whole);
DEFINE_SHANI_FAST(search_shani_fast1,1)
DEFINE_SHANI_FAST(search_shani_fast2,2)
DEFINE_SHANI_FAST(search_shani_fast4,4)

#define DEFINE_SHANI_ENGINE(NAME,FAST)                                                                          \
__attribute__((unused))                                                                                         \
static int search_ ## NAME(const search_job_t *job,u64_t first,u64_t count,u64_t *hits,int max_hits)            \
{                                                                                                               \
  int whole,n_hits;                                                                                             \
  u64_t piece = shani_piece(job,&whole);                                                                        \
  if(piece == 0)                                                                                                \
    return search_shani_generic(job,first,count,hits,max_hits); /* SD */                                       \
  n_hits = FAST(job,first,count,hits,max_hits,piece,whole);                                                     \
  sort_hits(hits,(n_hits < max_hits) ? n_hits : max_hits); /* lanes find hits out of order */                   \
  return n_hits;                                                                                                \
}

DEFINE_SHANI_ENGINE(shani,search_shani_fast1)
DEFINE_SHANI_ENGINE(shani_x2,search_shani_fast2)
DEFINE_SHANI_ENGINE(shani_x4,search_shani_fast4)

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

#endif

#endif
