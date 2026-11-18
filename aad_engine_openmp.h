//
// AAD_A1 --- Group 1: OpenMP engines (recommended): many cores, each one running a single-core engine
//
// one macro, DEFINE_OMP_ENGINE, wraps any single-core engine (scalar, avx2, ...) into a multi-core one
//
// follows the engine interface of aad_search.h (search_engine_t):
//   searches the counters first .. first+count-1, stores up to max_hits winning counters, returns the number of hits
//
// how one engine call works:
//
//   OA: the range is cut into pieces of OMP_PIECE counters (~1 ms on one core) handed out DYNAMICALLY:
//       a thread that finishes a piece takes the next one, so fast cores (P-cores of a hybrid CPU) simply do more
//       pieces and nobody waits at the end for a slow core (a static equal split would)
//   OB: each piece calls the inner engine with a small local hit buffer; hits are rare, so they are merged into
//       hits[] inside a critical section; at the end they are sorted (smallest counter first, like every engine)
//
// number of threads: the OpenMP default (all hardware threads) or OMP_NUM_THREADS=N
// the inner engines are thread-safe: they only use local arrays and never write the job
//
// requires: aad_engine_scalar.h, aad_engine_simd.h (for sort_hits and the SIMD engines), compile with -fopenmp
//

#ifndef AAD_ENGINE_OPENMP
#define AAD_ENGINE_OPENMP

#ifdef _OPENMP

#define OMP_PIECE      (1ul << 16) // counters per piece
#define OMP_LOCAL_HITS 16          // hits kept per piece (a piece has ~1 hit only with 16 zero bits)

#define DEFINE_OMP_ENGINE(NAME,INNER_ENGINE)                                                                    \
__attribute__((unused))                                                                                         \
static int search_ ## NAME(const search_job_t *job,u64_t first,u64_t count,u64_t *hits,int max_hits)            \
{                                                                                                               \
  long n_pieces = (long)((count + OMP_PIECE - 1u) / OMP_PIECE);                                                 \
  int n_hits = 0;                                                                                               \
  _Pragma("omp parallel for schedule(dynamic)")                                                                 \
  for(long piece = 0;piece < n_pieces;piece++)                                                                  \
  {                                                                                                             \
    u64_t start = first + (u64_t)piece * OMP_PIECE;                                                             \
    u64_t len = (piece == n_pieces - 1) ? count - (u64_t)piece * OMP_PIECE : OMP_PIECE; /* last one: shorter */ \
    u64_t local[OMP_LOCAL_HITS];                                                                                \
    int n = INNER_ENGINE(job,start,len,local,OMP_LOCAL_HITS);                                                   \
    if(n > 0)                                                                                                   \
    {                                                                                                           \
      _Pragma("omp critical(aad_omp_hits)")                                                                     \
      {                                                                                                         \
        int kept = (n < OMP_LOCAL_HITS) ? n : OMP_LOCAL_HITS;                                                   \
        for(int j = 0;j < kept;j++)                                                                             \
        {                                                                                                       \
          if(n_hits < max_hits)                                                                                 \
            hits[n_hits] = local[j];                                                                            \
          n_hits++;                                                                                             \
        }                                                                                                       \
        n_hits += n - kept; /* hits the piece found but could not store: still counted */                       \
      }                                                                                                         \
    }                                                                                                           \
  }                                                                                                             \
  sort_hits(hits,(n_hits < max_hits) ? n_hits : max_hits);                                                      \
  return n_hits;                                                                                                \
}


//
// omp = threads x the best SIMD engine of this processor; omp_scalar = threads only (to compare in the report)
//

#if defined(__AVX512F__)
DEFINE_OMP_ENGINE(omp,search_avx512f)
#elif defined(__AVX2__)
DEFINE_OMP_ENGINE(omp,search_avx2)
#elif defined(__AVX__)
DEFINE_OMP_ENGINE(omp,search_avx)
#elif defined(__ARM_NEON)
DEFINE_OMP_ENGINE(omp,search_neon)
#else
DEFINE_OMP_ENGINE(omp,search_scalar)
#endif

DEFINE_OMP_ENGINE(omp_scalar,search_scalar)

#endif

#endif
