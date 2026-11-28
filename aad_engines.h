//
// AAD_A1 --- the list of engines (N1): the search program, the tests and the benchmark pick engines from here
//
// to add an engine: include its header and add one line { "name", function, batch } to engines[]
// (Group 1: avx, avx2, avx512f, neon, openmp ...   Group 2: cuda, shani, armsha, ...)
//
// batch = how many counters per engine call: big enough that the call overhead is negligible, small enough
//         that the caller can check the clock / print progress often (2^20 is ~0.1 s for the scalar engine)
//

#ifndef AAD_ENGINES
#define AAD_ENGINES

#include "aad_engine_scalar.h"
#include "aad_engine_simd.h"
#include "aad_engine_openmp.h"
#include "aad_engine_shani.h" // Group 2: SHA1 instructions, x86 SHA-NI and ARM (needs the OpenMP macro)
#include "aad_engine_wasm.h"  // only for WebAssembly with SIMD (make wasm)
#ifdef AAD_CUDA
# include "aad_engine_cuda.h" // only in CUDA builds: make CUDA=1
#endif
#ifdef AAD_METAL
# include "aad_engine_metal.h" // only in Metal builds (macOS): make METAL=1
#endif

typedef struct
{
  const char *name;
  search_engine_t fn;
  u64_t batch;
}
engine_info_t;

static const engine_info_t engines[] =
{
  { "scalar", search_scalar, 1ul << 20 },
#if defined(__AVX__)
  { "avx", search_avx, 1ul << 22 },
#endif
#if defined(__AVX2__)
  { "avx2", search_avx2, 1ul << 22 },
#endif
#if defined(__AVX512F__)
  { "avx512f", search_avx512f, 1ul << 22 },
#endif
#if defined(__ARM_NEON)
  { "neon", search_neon, 1ul << 22 },
#endif
#if defined(__wasm_simd128__)
  { "wasm_simd", search_wasm_simd, 1ul << 22 },
  { "wasm_simd8", search_wasm_simd8, 1ul << 22 },
#endif
#ifdef _OPENMP
  { "omp", search_omp, 1ul << 28 },
  { "omp_scalar", search_omp_scalar, 1ul << 26 },
#endif
#ifdef AAD_HW_SHA_X86
  { "shani", search_shani, 1ul << 22 },
  { "shani_x2", search_shani_x2, 1ul << 22 },
  { "shani_x4", search_shani_x4, 1ul << 22 },
# ifdef _OPENMP
  { "omp_shani", search_omp_shani, 1ul << 28 },
#  ifdef __AVX2__
  { "omp_hybrid", search_omp_hybrid, 1ul << 28 },
#  endif
# endif
#endif
#ifdef AAD_HW_SHA_ARM
  { "armsha", search_armsha, 1ul << 22 },
  { "armsha_x2", search_armsha_x2, 1ul << 22 },
  { "armsha_x4", search_armsha_x4, 1ul << 22 },
  { "armsha_x8", search_armsha_x8, 1ul << 22 },
# ifdef _OPENMP
  { "omp_armsha", search_omp_armsha, 1ul << 28 },
# endif
#endif
#ifdef AAD_CUDA
  { "cuda", search_cuda, CUDA_BATCH },
#endif
#ifdef AAD_METAL
  { "metal", search_metal, METAL_BATCH },
#endif
};

#define N_ENGINES ((int)(sizeof(engines) / sizeof(engines[0])))

__attribute__((unused))
static const engine_info_t *find_engine(const char *name)
{
  for(int i = 0;i < N_ENGINES;i++)
    if(strcmp(engines[i].name,name) == 0)
      return &engines[i];
  fprintf(stderr,"unknown engine \"%s\"; available:",name);
  for(int i = 0;i < N_ENGINES;i++)
    fprintf(stderr," %s",engines[i].name);
  fprintf(stderr,"\n");
  return NULL;
}

#endif
