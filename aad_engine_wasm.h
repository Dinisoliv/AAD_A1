//
// AAD_A1 --- WebAssembly SIMD engines (group 2, WebAssembly ± SIMD): wasm_simd (4 lanes) and wasm_simd8 (8 lanes)
//
// only compiled for WebAssembly with the SIMD extension (emcc -msimd128 defines __wasm_simd128__); every other build
// sees an empty header, so nothing changes there
//
//   the teacher's SHA1_UPDATE macro (aad_sha1.h) on GCC/clang generic vectors of unsigned 32-bit words: clang turns
//   +, ^, &, |, ~, << and >> on them into WebAssembly v128 instructions (i32x4.add, v128.xor, i32x4.shl, i32x4.shr_u, ...)
//   wasm_simd:  one v128 per word = 4 attempts at once (like avx / neon)
//   wasm_simd8: two v128 per word = 8 attempts at once; WebAssembly has no 256-bit vectors, so clang splits every
//               operation in two: the same instructions, but two independent chains per step (more parallel work for
//               the processor running the browser)
//   the search loop is Guilherme's DEFINE_SIMD_ENGINE (aad_engine_simd.h), unchanged
//
// decisions:
//   W1: unsigned vector type (not the teacher's signed v4si): ROTATE needs a LOGICAL right shift (>> on a signed
//       vector would copy the sign bit)
//   W2: generic vectors instead of wasm_simd128.h intrinsics: the same source works for 4 and 8 lanes, and is the
//       same code style as the teacher's avx/avx2 functions
//
// requires: aad_data_types.h, aad_sha1.h, aad_search.h, aad_engine_scalar.h, aad_engine_simd.h
//

#ifndef AAD_ENGINE_WASM
#define AAD_ENGINE_WASM

#if defined(__wasm_simd128__)

typedef u32_t v4su_wasm __attribute__((vector_size(16))) __attribute__((aligned(16)));
typedef u32_t v8su_wasm __attribute__((vector_size(32))) __attribute__((aligned(16)));

__attribute__((unused))
static void sha1_update_wasm_simd(v4su_wasm *interleaved4_chunk_data,v4su_wasm *interleaved4_hash)
{ // four interleaved messages -> four interleaved SHA1 secure hashes
# define T                v4su_wasm
# define C(c)             (v4su_wasm){ c,c,c,c }
# define ROTATE(x,n)      (((x) << (n)) | ((x) >> (32 - (n))))
# define CHUNK_DATA(idx)  interleaved4_chunk_data[idx]
# define HASH(idx)        interleaved4_hash[idx]
  SHA1_UPDATE();
# undef T
# undef C
# undef ROTATE
# undef CHUNK_DATA
# undef HASH
}

__attribute__((unused))
static void sha1_update_wasm_simd8(v8su_wasm *interleaved8_chunk_data,v8su_wasm *interleaved8_hash)
{ // eight interleaved messages -> eight interleaved SHA1 secure hashes
# define T                v8su_wasm
# define C(c)             (v8su_wasm){ c,c,c,c,c,c,c,c }
# define ROTATE(x,n)      (((x) << (n)) | ((x) >> (32 - (n))))
# define CHUNK_DATA(idx)  interleaved8_chunk_data[idx]
# define HASH(idx)        interleaved8_hash[idx]
  SHA1_UPDATE();
# undef T
# undef C
# undef ROTATE
# undef CHUNK_DATA
# undef HASH
}

DEFINE_SIMD_ENGINE(wasm_simd,4,v4su_wasm,sha1_update_wasm_simd,16)
DEFINE_SIMD_ENGINE(wasm_simd8,8,v8su_wasm,sha1_update_wasm_simd8,16)

#endif

#endif
