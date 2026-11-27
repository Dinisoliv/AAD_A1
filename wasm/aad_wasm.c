//
// AAD_A1 --- WebAssembly version (group 2, WebAssembly ± SIMD): the C side of the browser page (wasm/index.html)
//
// the same front-ends (aad_formats.h) and engines (aad_engines.h) as sha1_search, compiled with Emscripten; every
// Web Worker of the page runs its own copy of this module on its own counters (no shared memory, so it works on any
// browser, phones included)
//
//   JavaScript writes the file into Emscripten's in-memory file system (FS.writeFile), then:
//     aad_prepare(name,zero_bits)   front-end chosen by the extension (like sha1_search): the job, kept here
//     aad_n_engines(), aad_engine_name(i), aad_engine_batch(i)
//     aad_search(engine,first,count) one call of the engine; returns the number of hits, aad_hit(i) gives them
//     aad_save(counter,out_name)    apply the counter, check the FULL SHA1 of the modified file (independently of the
//                                   engine, like sha1_search), save it into the in-memory file system; returns the hex
//                                   SHA1, or "" if the hash does not end in zero_bits zero bits
//     aad_job_info()                one line describing the job
//   counters cross the JavaScript boundary as doubles: exact up to 2^53 (our nonces: at most 10^12 or 2^42 counters)
//
// build: make wasm (needs emcc: source ~/emsdk/emsdk_env.sh)
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <emscripten.h>
#include "aad_data_types.h"
#include "aad_sha1_cpu.h"
#include "aad_search.h"
#include "aad_file_core.h"
#include "aad_formats.h"
#include "aad_engines.h"

#define WASM_MAX_HITS 64

static search_job_t wasm_job;
static file_buf_t wasm_file;
static int wasm_have_job = 0,wasm_zero_bits = 32;
static u64_t wasm_hits[WASM_MAX_HITS];
static char wasm_text[200];

EMSCRIPTEN_KEEPALIVE int aad_prepare(const char *file_name,int zero_bits)
{
  if(wasm_have_job)
    free(wasm_file.data);
  wasm_have_job = 0;
  if(prepare_file(file_name,zero_bits,&wasm_file,&wasm_job) != 0)
    return -1;
  wasm_have_job = 1;
  wasm_zero_bits = zero_bits;
  return wasm_job.n_tail_chunks;
}

EMSCRIPTEN_KEEPALIVE int aad_n_engines(void)
{
  return N_ENGINES;
}

EMSCRIPTEN_KEEPALIVE const char *aad_engine_name(int i)
{
  return (i >= 0 && i < N_ENGINES) ? engines[i].name : "";
}

EMSCRIPTEN_KEEPALIVE double aad_engine_batch(int i)
{
  return (i >= 0 && i < N_ENGINES) ? (double)engines[i].batch : 0.0;
}

EMSCRIPTEN_KEEPALIVE int aad_search(int engine,double first,double count)
{
  if(!wasm_have_job || engine < 0 || engine >= N_ENGINES || first < 0.0 || count < 1.0)
    return -1;
  return engines[engine].fn(&wasm_job,(u64_t)first,(u64_t)count,wasm_hits,WASM_MAX_HITS);
}

EMSCRIPTEN_KEEPALIVE double aad_hit(int i)
{
  return (i >= 0 && i < WASM_MAX_HITS) ? (double)wasm_hits[i] : -1.0;
}

EMSCRIPTEN_KEEPALIVE const char *aad_save(double counter,const char *out_name)
{
  u32_t hash[5];

  wasm_text[0] = '\0';
  if(!wasm_have_job || counter < 0.0)
    return wasm_text;
  apply_counter(&wasm_job,(u64_t)counter,&wasm_file);
  sha1_buffer(wasm_file.data,wasm_file.size,hash); // full SHA1 of the whole modified file
  if((hash[4] & hit_mask(wasm_zero_bits)) != 0u || save_file(out_name,&wasm_file) != 0)
    return wasm_text;
  sha1_to_hex(hash,wasm_text);
  return wasm_text;
}

EMSCRIPTEN_KEEPALIVE const char *aad_job_info(void)
{
  if(!wasm_have_job)
    return "no job";
  snprintf(wasm_text,sizeof(wasm_text),"%ld bytes, %d nonce bytes, radix %d, %d tail chunk%s%s",wasm_file.size,
           wasm_job.nonce_len,wasm_job.radix,wasm_job.n_tail_chunks,(wasm_job.n_tail_chunks == 1) ? "" : "s",
           (wasm_job.crc_pos >= 0) ? ", PNG CRC" : "");
  return wasm_text;
}
