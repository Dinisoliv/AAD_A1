//
// AAD_A1 --- Group 1: SIMD engines (avx: mandatory; avx2, avx512f: optional; neon: mandatory on ARM)
//
// one macro, DEFINE_SIMD_ENGINE, generates the engine for any number of lanes N (like the teacher's DO_TEST
// in aad_sha1_cpu_tests.c), using the teacher's vector SHA1 chunk functions of aad_sha1_cpu.h
//
// follows the engine interface of aad_search.h (search_engine_t):
//   searches the counters first .. first+count-1, stores up to max_hits winning counters, returns the number of hits
//
// how one engine call works:
//
//   1. work split: per = count / N; lane L searches its own CONTIGUOUS range  first + L*per ... first + (L+1)*per - 1
//      (so every lane only adds 1 per step: one next_nonce() per lane, no divisions, PNG CRC still updated)
//      the 0..N-1 leftover counters at the end go to search_scalar()
//   2. every lane has its own scalar tail lt[L][] (the odometer works on it, exactly as in the scalar engine)
//   3. the vector SHA1 wants the tails INTERLEAVED (transposed): word w of lane L is at it[w][L], so it[w][0..N-1]
//      is one vector; only the words that hold nonce (or CRC) bytes are copied again after each next_nonce()
//   4. one step = N attempts: midstate broadcast to all lanes, vector sha1_update on each tail chunk,
//      then each lane checks its own hash[4]
//   5. hits are found out of order (lane by lane), so they are sorted at the end (sha1_search takes the first one)
//
// job->tail is never modified (several engines/threads may share one job), same rule as the scalar engine
//
// requires: aad_data_types.h, aad_sha1_cpu.h, aad_search.h, aad_engine_scalar.h
//

#ifndef AAD_ENGINE_SIMD
#define AAD_ENGINE_SIMD

//
// sort the stored hits (at most max_hits of them) in increasing order; insertion sort: there are only a few
//

static inline void sort_hits(u64_t *hits,int n)
{
  for(int i = 1;i < n;i++)
  {
    u64_t x = hits[i];
    int j = i - 1;
    for(;j >= 0 && hits[j] > x;j--)
      hits[j + 1] = hits[j];
    hits[j + 1] = x;
  }
}


//
// DEFINE_SIMD_ENGINE(NAME,N_LANES,VECTOR_TYPE,UPDATE_FUNCTION,ALIGNMENT) defines search_NAME()
//

#define DEFINE_SIMD_ENGINE(NAME,N_LANES,VECTOR_TYPE,UPDATE_FUNCTION,ALIGNMENT)                                    \
__attribute__((unused))                                                                                         \
static int search_ ## NAME(const search_job_t *job,u64_t first,u64_t count,u64_t *hits,int max_hits)            \
{                                                                                                               \
  u32_t lt[N_LANES][MAX_TAIL_CHUNKS * 16];                                    /* per-lane scalar tails */       \
  u32_t it[MAX_TAIL_CHUNKS * 16][N_LANES] __attribute__((aligned(ALIGNMENT))); /* interleaved tails */          \
  u32_t ih[5][N_LANES] __attribute__((aligned(ALIGNMENT)));                   /* interleaved hashes */          \
  u32_t mask = hit_mask(job->zero_bits);                                                                        \
  u64_t per = count / (u64_t)(N_LANES),done = per * (u64_t)(N_LANES);                                           \
  int n_words = 16 * job->n_tail_chunks,n_hits = 0,stored;                                                      \
  /* the only tail words that next_nonce() can change: the nonce bytes and, for PNG, the CRC bytes */           \
  int w_lo = job->nonce_pos >> 2,w_hi = (job->nonce_pos + job->nonce_len - 1) >> 2;                             \
  if(job->crc_pos >= 0)                                                                                         \
  {                                                                                                             \
    if((job->crc_pos >> 2) < w_lo)                                                                              \
      w_lo = job->crc_pos >> 2;                                                                                 \
    if(((job->crc_pos + 3) >> 2) > w_hi)                                                                        \
      w_hi = (job->crc_pos + 3) >> 2;                                                                           \
  }                                                                                                             \
  if(per > 0u)                                                                                                  \
  {                                                                                                             \
    /* 1+2+3. each lane: its own tail with the digits of its first counter, interleaved into it[][] */          \
    for(int lane = 0;lane < N_LANES;lane++)                                                                     \
    {                                                                                                           \
      for(int w = 0;w < n_words;w++)                                                                            \
        lt[lane][w] = job->tail[w];                                                                             \
      write_nonce(job,lt[lane],first + (u64_t)lane * per);                                                      \
      for(int w = 0;w < n_words;w++)                                                                            \
        it[w][lane] = lt[lane][w];                                                                              \
    }                                                                                                           \
    for(u64_t k = 0;k < per;k++)                                                                                \
    {                                                                                                           \
      /* 4. N attempts at once: midstate in every lane, then the tail chunks */                                 \
      for(int i = 0;i < 5;i++)                                                                                  \
        for(int lane = 0;lane < N_LANES;lane++)                                                                 \
          ih[i][lane] = job->midstate[i];                                                                       \
      for(int c = 0;c < job->n_tail_chunks;c++)                                                                 \
        UPDATE_FUNCTION((VECTOR_TYPE *)&it[16 * c][0],(VECTOR_TYPE *)&ih[0][0]);                                \
      for(int lane = 0;lane < N_LANES;lane++)                                                                   \
      {                                                                                                         \
        /* hit? */                                                                                              \
        if((ih[4][lane] & mask) == 0u)                                                                          \
        {                                                                                                       \
          if(n_hits < max_hits)                                                                                 \
            hits[n_hits] = first + (u64_t)lane * per + k;                                                       \
          n_hits++;                                                                                             \
        }                                                                                                       \
        /* next counter of this lane (odometer), and copy the changed words back into it[][] */                 \
        next_nonce(job,lt[lane]);                                                                               \
        for(int w = w_lo;w <= w_hi;w++)                                                                         \
          it[w][lane] = lt[lane][w];                                                                            \
      }                                                                                                         \
    }                                                                                                           \
  }                                                                                                             \
  /* 1. the 0..N-1 leftover counters: scalar engine */                                                          \
  if(done < count)                                                                                              \
  {                                                                                                             \
    stored = (n_hits < max_hits) ? n_hits : max_hits;                                                           \
    n_hits += search_scalar(job,first + done,count - done,hits + stored,max_hits - stored);                     \
  }                                                                                                             \
  /* 5. increasing order */                                                                                     \
  sort_hits(hits,(n_hits < max_hits) ? n_hits : max_hits);                                                      \
  return n_hits;                                                                                                \
}


//
// the engines this processor can run (-march=native decides which of these macros are defined)
//

#if defined(__AVX__)
DEFINE_SIMD_ENGINE(avx,4,v4si,sha1_update_avx,16)
#endif

#if defined(__AVX2__)
DEFINE_SIMD_ENGINE(avx2,8,v8si,sha1_update_avx2,32)
#endif

#if defined(__AVX512F__)
DEFINE_SIMD_ENGINE(avx512f,16,v16si,sha1_update_avx512f,64)
#endif

#if defined(__ARM_NEON)
DEFINE_SIMD_ENGINE(neon,4,uint32x4_t,sha1_update_neon,16)
#endif

#endif
