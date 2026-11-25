//
// AAD_A1 --- Metal engine (Group 1, "other framework"): the C side of aad_engine_metal.m
//
// follows the engine interface of aad_search.h (search_engine_t), so sha1_search, search_tests, the benchmark and the
// clients use it like any other engine:  ./sha1_search -e metal FILE
//
// build: macOS only, make METAL=1 (MTD); the kernel source aad_search_metal_kernel.metal, aad_data_types.h and
//        aad_sha1.h are read from the current folder when the engine starts (MTA, MTC)
//
// requires: aad_search.h
//

#ifndef AAD_ENGINE_METAL
#define AAD_ENGINE_METAL

#define METAL_MAX_HITS 256           // hits stored per launch (same value in aad_search_metal_kernel.metal)
#ifndef METAL_PER_THREAD
# define METAL_PER_THREAD 1024u      // counters per GPU thread (tuned on the M5: 512..4096 within ~3 %, 256 is ~6 % slower)
#endif
#ifndef METAL_GROUP
# define METAL_GROUP 64u             // GPU threads per threadgroup (tuned on the M5: 64..1024 within a few %)
#endif
#ifndef METAL_MAX_LAUNCH
# define METAL_MAX_LAUNCH (1ull << 28) // counters per GPU launch (keeps one command buffer short)
#endif
#ifndef METAL_BATCH
# define METAL_BATCH (1ull << 30)    // counters per search_metal() call (aad_engines.h)
#endif

int search_metal(const search_job_t *job,u64_t first,u64_t count,u64_t *hits,int max_hits);

#endif
