# AAD_A1: Group 1 (CPU SIMD line), details

Moved from `PROGRESS.md` on 2026-11-25, text unchanged; the short status is in [PROGRESS.md](../PROGRESS.md).

## Group 1: CPU SIMD line

| Task | Type | Status | Who | Notes |
|---|---|---|---|---|
| PDF front-end | mandatory | ✅ | Guilherme | `prepare_pdf()` in `aad_formats.h`; 32-bit hit, `pdfinfo` OK |
| PPM front-end | mandatory | ✅ | Rafael | `prepare_ppm()` in `aad_formats.h` (LSB nonce, 1-chunk sizing); 32-bit hit read by the teacher's `aad_ppm.h` |
| SIMD engine AVX / NEON | mandatory | ✅ AVX · ✅ NEON (run and tested on an Apple M5, 2026-11-22) | Guilherme | `aad_engine_simd.h`; avx 1.47x scalar on PPM (i7-12700H, 3 x 10 s, 2026-11-24); neon 1.77x scalar (Apple M5, 5 s runs) |
| SIMD engine AVX2 / AVX-512 | optional | ✅ AVX2 · ✅ AVX-512 (measured on the i9-10940X of the GPU server, 2026-11-30) | Guilherme | same macro; avx2 2.51x scalar on PPM (i7-12700H, 3 x 10 s); avx512f 1.15x avx2 (3.59e9 vs 3.11e9, i9-10940X, 3 x 60 s, [results](results.md)) |
| OpenMP | recommended | ✅ engine, scaling curve with energy (2026-11-24) | Guilherme | `aad_engine_openmp.h`; 20 threads = 5.4x one thread, 14.6x scalar, 8.5x scalar attempts/J |
| Server + clients | recommended | ✅ works with 2 clients, all 4 formats, macOS + Linux clients; across 2 real machines on 2026-11-30 (Apple M5 server, Core Ultra 7 255H client) | Rafael | `sha1_server.c`, `sha1_client.c`, `aad_net.h`; 2 clients = 96..99 % of their summed speed |
| Other framework | optional | ✅ Metal on the Apple M5 GPU (`make METAL=1`, engine `metal`) | Rafael | `aad_search_metal_kernel.metal`, `aad_engine_metal.m`; 32-bit hits on all 4 formats; 8.5..9.2e10 attempts/min = ~14x `omp` (10 CPU cores) on the same chip |
| Energy: CPU | recommended | ✅ | Rafael + Guilherme + Dinis | RAPL: scalar on ThinkPad; all 5 CPU engines x 4 formats on the i7-12700H (2026-11-24); i7-1355U: 4 formats, power modes, scaling, SHA-NI (2026-11-28..30, [results](results.md)) |

### Group 1: SIMD engines (avx, avx2, avx512f, neon)

**What:** N attempts at once on one core, using the teacher's vector chunk functions (`sha1_update_avx` 4 lanes,
`_avx2` 8, `_avx512f` 16, `_neon` 4).

**How (`aad_engine_simd.h`):**
- One macro `DEFINE_SIMD_ENGINE(NAME, N, vector type, update function, alignment)` generates `search_NAME()`
  (like the teacher's `DO_TEST`); each instance is compiled only if `-march=native` enables that instruction set,
  and `aad_engines.h` registers it under the same `#if` (batch 2^22).
- Work split: `per = count / N`; lane L searches its own contiguous range `first + L*per ...`, so each lane only adds 1
  per step (one `next_nonce()` per lane, odometer + PNG CRC unchanged). The 0..N-1 leftover counters go to `search_scalar()`.
- Each lane keeps a scalar tail; the vector SHA1 reads an **interleaved** copy (`it[word][lane]`). After `next_nonce()`
  only the words holding nonce (or CRC) bytes are copied back.
- One step: midstate in every lane, vector update on each tail chunk, each lane tests its own `hash[4]`.
- Hits come out of order (lane by lane) and are sorted at the end, so `sha1_search` still takes the smallest.

**Decisions:**
- SA1: one macro for every lane count (AVX2/AVX-512/NEON for free; one code path to test).
- SB1: contiguous range per lane (one odometer step per lane per attempt, not N).
- SC1: leftover counters by the scalar engine (any `count` works, no special cases in the vector loop).

**Test:** `make test` → `ALL 35 CHECKS PASSED` (avx and avx2 = scalar on the 1-chunk and 2-chunk PPM, plus a new check on
1000003 counters from 777, not a multiple of the lanes). `./sha1_search -e avx -z 24` and `-e avx2 -z 24` on
`example_frame_001.ppm` → counter 5302264, `sha1sum` ends in `000000`.

**Speed (i7-12700H, `-B 5 -r 3`, quick runs, power mode not recorded):** scalar 1.73e7/s, avx 2.65e7/s (1.53x),
avx2 4.46e7/s (2.58x). Teacher's `sha1_cpu_tests` on the same machine: avx 3.31e7, avx2 6.13e7 chunks/s, so the engine
reaches ~80 % / ~73 % of the raw chunk rate; the rest is the per-lane odometer and nonce-word copy (tuning idea:
copy only the words the odometer actually changed). Report-quality runs (`make bench`, 3 x 60 s, with RAPL) still to do.

### Group 1: PDF front-end

**What:** `sha1_search FILE.pdf` works: a comment line with a 12-digit nonce is inserted just before the last `startxref`.

**How (`prepare_pdf()` in `aad_formats.h`):**
- Checks `%PDF-` and a `startxref` at the start of a line (the last one, so files with incremental updates work too).
- Inserts `%` + F spaces + 12 digits + `\n` at the start of that line (safe: the number after `startxref` points to the
  xref table, which is earlier in the file). Nonce: radix 10, base `'0'` (10^12 ≈ 2^40 counters).
- New helpers: `find_last()` (moved from `search_tests.c`) and `file_insert()` (`realloc` + `memmove`; the comment can
  be up to 77 bytes, more than the 64 spare bytes of `load_file()`).
- `prepare_file()` picks it for `.pdf`.

**Decisions:**
- PA: F (0..63 filler spaces) is the smallest value that puts digits + the rest of the file + padding in ONE tail chunk
  (like the PPM's M2); F = 0 for the teacher's PDF, so our output has exactly the teacher's template layout.
- PB: an existing `%` + spaces + 12 `[0-9N]` line before `startxref` (teacher's template, our own `_final.pdf`) is reused,
  nothing inserted.

**Test:** `make test` → `ALL 45 CHECKS PASSED`. New section 5b: the original PDF + counter `004051364713` = the teacher's
`deti_4_2_37_final.pdf` byte by byte; the template's comment is reused; a badly aligned PDF gets filler spaces and 1 tail
chunk (midstate + tail = full SHA1); a PPM and a PDF without `startxref` are rejected. Section 6 also runs every engine on
the PDF (radix 10: carries across lanes).

**Real run:** `./sha1_search -e avx2 examples/deti_4_2_37_original.pdf` → counter 4051364713 (the teacher's own one,
also searched from 0) after 78 s at 3.1e9 attempts/min; `sha1sum` = `f04350e83b1f1bb340ae2c81f7b9b10e00000000`;
`pdfinfo` reads it (1 page, same as the original).

### Group 1: OpenMP engines (omp, omp_scalar)

**What:** many cores at once, each running a single-core engine: `omp` = threads x the best SIMD engine (avx2 here),
`omp_scalar` = threads only (to separate the two speed-ups in the report).

**How (`aad_engine_openmp.h`):**
- One macro `DEFINE_OMP_ENGINE(NAME, inner engine)`; compiled only with `-fopenmp` (now in `SEARCH_CFLAGS`).
- The range is cut into pieces of 2^16 counters; `#pragma omp parallel for schedule(dynamic)` hands them out.
- Each piece calls the inner engine with a local hit buffer; hits are merged in a critical section, then sorted.
- Threads: all hardware threads by default, or `OMP_NUM_THREADS=N`.
- `make scaling LABEL=x [ENGINE=omp] [THREADS="..."]`: 3 x 20 s per thread count into `results.csv`,
  thread count in the label (`x-t8`), so the CSV format is unchanged.

**Decisions:**
- OA: dynamic pieces, not a static equal split (the i7-12700H is hybrid: 6 P-cores with 2 threads each + 8 slower E-cores).
- OB: local hit buffers + critical section (hits are rare; no locking in the hot loop).
- OC: thread count from `OMP_NUM_THREADS` and recorded in the label (no new program option, no CSV change).

**Test:** `make test` → `ALL 57 CHECKS PASSED` (omp and omp_scalar = scalar on both PPMs and the PDF, also on the awkward range);
same with `OMP_NUM_THREADS=1`. 32-bit runs with `-e omp`: PDF → counter 4051364713 in 14.3 s, PPM → counter 1150101451
in 4.8 s (both the smallest hits, as found by scalar/avx2 before: hits merged and sorted correctly).

**Quick scaling curve** (i7-12700H, `example_frame_001.ppm`, `-B 4 -r 3`, median, power mode not recorded, threads not pinned):

| Threads | 1 | 2 | 4 | 6 | 8 | 10 | 12 | 14 | 16 | 18 | 20 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| omp (x avx2), attempts/s | 4.46e7 | 8.92e7 | 1.47e8 | 2.00e8 | 2.03e8 | 2.21e8 | 2.37e8 | 2.57e8 | 2.58e8 | 2.58e8 | 2.60e8 |
| omp speedup vs 1 thread | 1.00 | 2.00 | 3.29 | 4.47 | 4.54 | 4.94 | 5.31 | 5.76 | 5.77 | 5.78 | 5.82 |
| omp_scalar, attempts/s | 1.82e7 | 3.37e7 | 5.88e7 | 7.70e7 | 8.61e7 | 9.67e7 | 1.05e8 | 1.15e8 | 1.11e8 | 1.08e8 | 1.04e8 |
| omp_scalar speedup | 1.00 | 1.85 | 3.23 | 4.22 | 4.72 | 5.30 | 5.77 | 6.32 | 6.08 | 5.91 | 5.73 |

Reading: 1 thread = the plain avx2 engine (no OpenMP overhead); best = 2.6e8/s = 1.56e10 attempts/min = **14x the scalar engine**
(≈ 17 s per 32-bit hit). Far from 20x: the laptop lowers its clock as more cores are busy (power limit), E-cores are slower,
and the 2nd thread of a P-core shares its SIMD units. To do: `make scaling` with RAPL readable (watts, attempts/J per thread count),
on AC power, with the power profile recorded.

### Group 1: OpenMP on the Mac (Apple M5, Homebrew libomp, 2026-11-25)

**What:** the macOS OpenMP path of the makefile (Homebrew `libomp`, untested until now) and a scaling curve on the M5
(4 performance + 6 efficiency cores), to compare with the i7-12700H curve above.

**Build:** with `brew install libomp`, `make` uses `-Xpreprocessor -fopenmp -I/opt/homebrew/opt/libomp/include` and
`-L/opt/homebrew/opt/libomp/lib -lomp` (`otool -L sha1_search` shows `libomp.dylib`); no warnings; `make test` →
`ALL 89 CHECKS PASSED` (4 engines: scalar, neon, omp, omp_scalar; same as the Linux build), so `omp` = threads x neon.

**32-bit hits with `omp` (10 threads, on AC power, Low Power Mode off):** PPM → counter 1150101451 in 7.1 s (9.7e9 attempts/min);
PNG → counter 10817045105 in 90.8 s (7.1e9 attempts/min); both output files byte-identical to the final files in `examples/`.

**Scaling curve, PRELIMINARY** (`make scaling LABEL=m5-ac ENGINE=... THREADS="1 2 3 4 5 6 7 8 9 10"`, `example_frame_001.ppm`, 3 x 20 s
per thread count, median, on AC power, Low Power Mode off; threads cannot be pinned on macOS; raw data in `results.csv`,
labels `m5-ac-tN`):

| Threads | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 |
|---|---|---|---|---|---|---|---|---|---|---|
| omp (x neon), attempts/min | 1.23e9 | 1.53e9 | 2.35e9 | 3.02e9 | 3.68e9 | 4.51e9 | 5.31e9 | 5.15e9 | 6.33e9 | 6.35e9 |
| omp speedup vs 1 thread | 1.00 | 1.25 | 1.92 | 2.46 | 3.00 | 3.68 | 4.33 | 4.20 | 5.16 | 5.18 |
| omp_scalar, attempts/min | 9.57e8 | 1.35e9 | 1.73e9 | 1.98e9 | 1.86e9 | 1.36e9 | 2.31e9 | 2.17e9 | 2.55e9 | 1.74e9 |
| omp_scalar speedup | 1.00 | 1.41 | 1.81 | 2.07 | 1.95 | 1.42 | 2.42 | 2.27 | 2.66 | 1.82 |

Reading: **not report quality**. Other programs used ~1.3 cores during the runs (Spotify ~31 % + audio ~8 %, WindowServer
~29 %, the Claude app ~38 %; OrbStack's VM also running), and the 3 runs of one setting differ a lot: omp_scalar at 10 threads
1.74e9 / 1.37e9 / 2.74e9, at 6 threads 1.27e9 / 1.55e9 / 1.36e9; omp at 8 threads 4.42e9 / 5.15e9 / 5.70e9. Noise alone does
not explain the low scaling (omp 5.2x and omp_scalar 1.8x at 10 threads, against 5.4x / 5.7x on the i7-12700H): 1 omp thread
gives 1.23e9, but neon on a performance core gave 1.9e9 (2026-11-23), so macOS probably ran the single thread on an
efficiency core (threads cannot be pinned on macOS). To do: rerun with no other programs open (Spotify, OrbStack stopped),
and compare 1 thread of omp with plain neon in the same conditions.

**Quiet rerun (2026-11-25, 18:08..18:35):** Spotify closed, OrbStack stopped, on AC power the whole time, Low Power Mode
off, nothing else started (the Claude app was open but idle); same command, label `m5-ac-quiet` in `results.csv`. The 3 runs
of one setting now mostly agree within 5 % (max ~20 %: omp 5 threads 5.0..6.1e9), instead of up to 2x before.

| Threads | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 |
|---|---|---|---|---|---|---|---|---|---|---|
| omp (x neon), attempts/min | 1.80e9 | 2.57e9 | 3.74e9 | 4.03e9 | 5.46e9 | 7.10e9 | 6.94e9 | 6.88e9 | 6.54e9 | 7.08e9 |
| omp speedup vs 1 thread | 1.00 | 1.43 | 2.08 | 2.24 | 3.04 | 3.95 | 3.86 | 3.83 | 3.64 | 3.94 |
| omp_scalar, attempts/min | 1.07e9 | 1.75e9 | 1.91e9 | 1.91e9 | 2.45e9 | 3.06e9 | 3.46e9 | 3.70e9 | 4.28e9 | 4.75e9 |
| omp_scalar speedup | 1.00 | 1.64 | 1.79 | 1.79 | 2.30 | 2.87 | 3.24 | 3.47 | 4.01 | 4.45 |

1 thread of omp vs plain neon (alternating, 2 rounds, 3 x 20 s): neon 1.83e9 / 1.70e9, omp with 1 thread 1.72e9 / 1.21e9:
usually the same (no OpenMP cost), but one run 30 % lower, consistent with macOS sometimes placing the single thread on an
efficiency core (threads cannot be pinned on macOS).

Reading: the noisy run above was mostly the background load (1 thread 1.23e9 -> 1.80e9; best 6.35e9 -> 7.10e9). omp stops
gaining at 6 threads (~7.1e9 = 3.95x one thread, 3.7x one neon core): the 6 efficiency cores add little once every core
runs vector code, and the chip shares one power/frequency budget. omp_scalar keeps scaling to 10 threads (4.45x) and reaches
2/3 of omp. Compare the i7-12700H: omp 5.4x at 20 threads (1.62e10). On the M5 the GPU (Metal, ~1.2e11) is ~17x omp.

### Group 1: Metal engine (Apple M5 GPU, "other framework", 2026-11-25)

**What:** the search on the M5's 10-core GPU with Metal, as an engine (`metal`) of `aad_engines.h`, so `sha1_search`,
`search_tests`, the benchmark and the server + clients use it like any other engine. macOS only; built with `make METAL=1`
(a plain `make` is unchanged: 4 engines, 89 checks, same Linux command line).

**How:**
- `aad_search_metal_kernel.metal`: `metal_search_kernel`, the same design as Dinis's `search_cuda_kernel` (CUDA step 2):
  thread n searches `per_thread` consecutive counters, `write_nonce()` once then `next_nonce()`; SHA1 with the teacher's
  `SHA1_UPDATE` macro (`ROTATE` = Metal's `rotate()`); hits with `atomic_fetch_add` (at most 256 stored per launch, all counted);
  any file type, PNG CRC included (byte by byte or with the per-digit tables).
- `aad_engine_metal.m` (Objective-C, the only non-C file): `search_metal()` with the engine signature; first call: reads
  `aad_data_types.h` + `aad_sha1.h` + the `.metal` file from the current folder, compiles them as one text, checks the job
  layout, creates shared buffers (unified memory: no copies); every call: copies the job only if it changed, launches of at
  most 2^28 counters, waits, collects the hits and sorts them.
- `aad_engine_metal.h`: `METAL_PER_THREAD` (1024), `METAL_GROUP` (64), `METAL_MAX_LAUNCH` (2^28), `METAL_BATCH` (2^30).
- makefile: `METAL=1` adds `-DAAD_METAL`, links `aad_engine_metal.o -framework Metal -framework Foundation`; rule for the `.o`
  (`cc -fobjc-arc`, same strict warnings); `make clean` removes it. `aad_engines.h`: one `#include` and one line.

**Decisions:**
- MTA: the kernel is compiled at run time (`newLibraryWithSource`), so the Command Line Tools are enough (no Xcode, no offline
  `metal` compiler).
- MTB: a prototype showed that Metal rejects pointers without an address space ("pointer type must have explicit address
  space qualifier"), so the helpers of `aad_search.h` (`tail_set_byte`, `tail_get_byte`, `hit_mask`, `update_tail_crc`,
  `write_nonce`, `next_nonce`) are copied into the kernel with `thread` / `constant` added; `aad_search.h` is untouched.
  The copy of `search_job_t` is checked at start-up: `metal_layout_kernel` reports `sizeof` and every field offset as Metal
  sees them, the host compares them with `offsetof()` in C and stops with a message if any differs.
- MTC: the run-time compiler cannot `#include` our files, so the host joins `aad_data_types.h`, `aad_sha1.h` and the kernel
  into one text (both headers are only typedefs and macros; their NEON part is skipped on the GPU).
- MTD: `make METAL=1`, like Dinis's `make CUDA=1`. MTE: the generic kernel first (any format), no fast 1-chunk kernel yet.

**Test:**
- `make METAL=1 && make test` → `ALL 99 CHECKS PASSED`: `metal` finds exactly the same hits as scalar on the 2 PPMs, the PDF,
  the PNG and the GZIP, also on the awkward range (1000003 counters from 777).
- Checked on purpose with changed copies of the `.metal` file: a wrong `rotate` → every metal check fails; `nonce_pos` and
  `nonce_len` swapped in the Metal struct → the engine stops at start-up ("job layout differs from C at check 5 (Metal 296,
  C 292)"); a kernel that skips the first counter of every thread → caught, but by only 1 check (a hit has to fall on a thread's
  first counter), so this kind of error is caught by luck, not by design.
- 32-bit hits (on AC power): PPM → 1150101451 in 1.2 s, PDF (`-s 5000000000`) → 7403127615 in 1.7 s, PNG → 10817045105 in 6.3 s,
  GZIP → 11648341971 in 6.2 s; all 4 output files byte-identical to the final files in `examples/`.

**Tuning** (PPM, 3 x 2 s per configuration, attempts/min; one run of the sweep, ~5 min of continuous load):

| per_thread \ group | 64 | 128 | 256 | 512 | 1024 |
|---|---|---|---|---|---|
| 32 | 5.90e10 | 5.94e10 | 5.94e10 | 5.72e10 | 5.51e10 |
| 64 | 7.11e10 | 6.97e10 | 6.82e10 | 6.70e10 | 6.51e10 |
| 128 | 7.36e10 | 7.60e10 | 7.46e10 | 7.11e10 | 7.30e10 |
| 256 | 7.97e10 | 7.56e10 | 7.93e10 | 8.17e10 | 8.25e10 |
| 512 | 8.68e10 | 8.73e10 | 8.68e10 | 8.66e10 | 8.60e10 |
| 1024 | **8.83e10** | 8.82e10 | 8.82e10 | 8.52e10 | 8.77e10 |
| 4096 | 8.74e10 | 8.70e10 | 8.42e10 | 8.08e10 | 8.06e10 |

Counters per thread matter (each thread pays `write_nonce`, with divisions, once), the group size only a few %. Back to back
(alternating, 2 rounds, 3 x 3 s): PPM 1024/64 = 9.1..9.2e10 vs 256/256 = 8.4..8.7e10 (+6 %), PNG the same for all (~8.8e10).
New defaults: 1024 counters per thread, 64 per group. The first, cold quick runs gave 1.1e11; under sustained load the chip
settles ~20 % lower, so the numbers below are the sustained ones.

**Benchmark** (`-B 10 -r 3 -m m5-metal -c results.csv`, on AC power, median): PPM 9.19e10, PDF 8.92e10, PNG 8.46e10,
GZIP 8.88e10 attempts/min (≈ 1.5e9 attempts/s, 2.8 s per 32-bit hit). On the same chip: ~14x `omp` on all 10 CPU cores
(6.3e9, preliminary), ~48x one neon core (1.9e9). Energy: not measured (macOS needs `sudo powermetrics`).

**To do (optional):** a fast kernel for 1 tail chunk (like CUDA step 5: precompute the rounds before the first changing word,
skip the last 4 rounds); energy with `powermetrics`.

**Fast kernel (2026-11-25), decisions MFA, MFB, MFC:** `metal_fast_kernel` for 1 tail chunk without CRC (PPM, PDF, GZIP;
PNG and 2-chunk jobs keep `metal_search_kernel`), like CUDA step 5: each thread finds the word NK of the first nonce byte that
can change in its range, computes SHA1 rounds 0..NK-1 once, and per attempt runs only rounds NK..75 (hit test
`midstate[4] + rotate(a76,30)`); the next nonce still uses `next_nonce()`. NK is a template parameter (16 copies, chosen
with a `switch`). `METAL_FAST=0` in the environment forces the generic kernel (A/B).
- First version, rounds in `#pragma unroll` loops: **3.5..8x slower** than generic (PPM 3.3e10, PDF 1.5e10, GZIP 2.0e10 vs
  ~1.2e11): Metal's compiler did not unroll the long loops, so `w[t]` had run-time indices and went to slow memory.
- Rounds written out with macros (like the teacher's `SHA1_UPDATE`, constant indices): PPM +4 %, but PDF and GZIP still
  -45 %: with decimal digits neighbouring threads get different NKs (ranges crossing a power of 10), so a SIMD group runs
  several template copies one after the other (Dinis saw the same in CUDA: PDF 31 % slower).
- `nk = simd_min(nk)` (one NK per SIMD group, the smallest is always safe, like Dinis's "one NK per warp"): faster than
  generic on all 3 formats. 3 rounds, alternating, 3 x 5 s each, on battery: PPM +8.6..+9.8 %, PDF +3.5..+7.7 %,
  GZIP +9.7..+13.4 % (the later the digits in the chunk, the more rounds are skipped: GZIP digits at byte 32, PDF at 16).
- Tests: 124 checks pass; a mutation of the fast kernel only (`rotate(a,29)`) makes exactly the PPM, PDF and GZIP metal
  checks fail (9) and nothing with `METAL_FAST=0`, so the fast kernel is the one used there; 32-bit hits on PPM (1.0 s),
  PDF (`-s 5000000000`, 1.6 s) and GZIP (6.2 s) byte-identical to the final files.
- Cost: the run-time compile of 16 unrolled copies makes the engine start in ~2 s (once per program).
- Sweep redone with the fast kernel (2026-11-25, 18:54..19:00, on AC power, Mac idle): per_thread 256..4096 x group
  32..256, PPM and GZIP, 3 x 2 s each. Flat: PPM 9.5e10..1.08e11, GZIP 9.9e10..1.09e11, nearly all within ~5 %;
  "best" 256/32 (1.08e11 / 1.08e11) vs the default 1024/64 (1.05e11 / 1.09e11). Back to back, 4 alternating pairs with
  a 10 s pause (3 x 5 s): the default is 8..12 % FASTER than 256/32 on both formats every time; 256/32 only won the sweep
  because it was measured first, on a cool chip. Defaults kept (1024 per thread, 64 per group). Lesson: on this laptop a
  long sweep drifts with temperature, so a sweep only shortlists and the final choice needs alternating back-to-back runs.

**PNG on the fast kernel, tried and reverted (2026-11-25, decisions MPA, MPB):** PNG jobs with per-digit CRC tables were
allowed into `metal_fast_kernel` (one condition in the host; the CRC needs no special case for NK, because tables exist only
when the whole nonce is before the CRC, see `job_prepare_crc_digits`). Correct: 124 checks pass, the `rotate(a,29)` mutation
of the fast kernel now also fails the 3 PNG checks, and the 32-bit PNG hit (counter 10817045105, 6.4 s) is byte-identical to
the final file with a good CRC (`parse_png`). But not faster: 4 alternating pairs (3 x 5 s, 15 s pause, on AC power)
generic 9.31..9.67e10 vs fast 9.38..9.55e10 (-2.0..+0.8 %), while PPM gained +8.4 % in the same conditions. Every PNG
attempt also updates the CRC in `next_nonce()` (table lookups, 4 bytes written at run-time positions), which hides the 12
rounds saved; Dinis's CUDA PNG kernel only gained by keeping the CRC in a register (a separate kernel, MPA option b, not
done). So PNG stays on the generic kernel; the change was reverted (no code left from it).

**Report benchmark + energy (fast kernel, 2026-11-25, on AC power, quiet):** `-B 10 -r 3 -m m5-metal-fast -c results.csv`;
power from `sudo powermetrics --samplers cpu_power,gpu_power -i 1000` (1 sample per second, matched to each benchmark by
time, first 2 s of each skipped); idle before the runs: CPU 1.2 W, GPU 3.4 W. `powermetrics` gives the chip's own estimate
(like RAPL / NVML), not a wall meter.

| Format | Attempts/min | GPU W | CPU+GPU W | Attempts/J (GPU) | Attempts/J (CPU+GPU) | s per 32-bit hit |
|---|---|---|---|---|---|---|
| PPM | 1.29e11 | 15.6 | 16.4 | 1.37e8 | 1.31e8 | 2.0 |
| PDF | 1.25e11 | 15.2 | 16.0 | 1.37e8 | 1.30e8 | 2.1 |
| PNG (generic kernel, CRC) | 1.10e11 | 14.5 | 15.2 | 1.26e8 | 1.21e8 | 2.3 |
| GZIP | 1.14e11 | 10.8 | 11.9 | 1.75e8 | 1.60e8 | 2.3 |

Reading: per joule the M5 GPU is ahead of the RTX 4090 (~1.0e8 attempts/J GPU, NVML), which is ~20x faster, and ~20x
ahead of omp on the i7-12700H (5.9e6 attempts/J, CPU package). GZIP drew less GPU power at a similar speed (one run, not
explained). These are higher than the generic kernel's sustained 8.5..9.2e10 above: the fast kernel, and a cool, quiet
machine on AC power.

### Group 1: server + clients (2026-11-23)

**What:** `sha1_server FILE` on one machine hands out counter ranges; any number of `sha1_client -e ENGINE HOST` on any
machines search them with any engine of `aad_engines.h` and report back. The first hit is checked and saved by the server.

**How:**
- `aad_net.h`: TCP helpers (`net_listen`, `net_connect`, `net_send`, line buffering with `net_fill`/`net_take_line`) and
  `job_to_text()` / `job_from_text()`. Protocol, one text line per message:
  `HELLO ENGINE LABEL MACHINE` → `JOB ...` → `RANGE FIRST COUNT` → `DONE FIRST COUNT SECONDS N HITS...` → ... → `STOP`.
- Job as text: counts, midstate, the tail words actually used and the nonce bases (245..444 characters for our files);
  `tail_file_offset/size` are not sent (only `apply_counter()` on the server needs them). The client checks every value
  with the same limits as `job_set_nonce()` / `job_enable_crc()`.
- `sha1_server.c`: one thread with `poll()`; ranges sized to ~`-t` seconds (default 10) from each client's speed, first range
  2^24 to measure it; a range goes to a redo list when its client disconnects or takes 5x the expected time, and the redo list
  is handed out first (cut to the receiving client's size); every reported hit is checked with a full SHA1 before saving;
  progress every 10 s; Ctrl-C stops the clients and still prints/writes the measurements; prints its IPv4 addresses for the clients.
- `sha1_client.c`: calls the engine in batches of its usual size, stops a range at the first batch with a hit.
- CSV (`-c`): same columns as `sha1_search -B`; one line per client (seconds = time searching) and one total line
  (engine `net`, seconds = wall time).
- makefile: `sha1_server`, `sha1_client` in `make` / `make clean`, `aad_net.h` in `SEARCH_HEADERS`; both in `.gitignore`.

**Decisions:**
- SVA: plain TCP sockets, no libraries. SVB: one line of text per message (readable, `nc`-testable, no byte-order issues).
- SVC: the client receives the prepared job as text (needs no file and no front-end code; PNG with CRC works too).
- SVD: ranges sized from each client's measured speed (~10 s). SVE: lost ranges are searched again (disconnect or 5x timeout).
- SVF: stop at the first hit, checked by the server with a full SHA1. SVG: one thread, `poll()`. SVH: per-client + total CSV lines.

**Test:**
- `make test` → `ALL 45 CHECKS PASSED`; new section 7: job → text → job for the 2 PPMs, the PDF and the PNG (with CRC): same
  fields and the same hashes for 1000 counters; bad lines rejected. This test found a bug (a line cut in the nonce digits was
  read past its end with `sscanf("%2x")`), fixed by checking 2 hex digits per byte.
- 24 bits, 2 clients (neon + scalar): hit 5302264 (same as `sha1_search`), `shasum` OK, both clients stop.
- Lost client: a neon client killed with `kill -9` mid-range; its range (109448707 + 96806280) was given to the next client first,
  in 2 pieces of its size, then new counters from 206254987. Ctrl-C on the server: clients stop, report printed.
- 32 bits, 2 clients on the M5 (neon + scalar): counter 1150101451 in 24.2 s, `shasum` = `c8577147...00000000` (same hit as
  scalar/neon alone); total 2.86e9 attempts/min = 96 % of the clients' sum (1.12e9 + 1.87e9).
- Known behaviour: a client finishes its current range (≤ ~10 s) before it reads STOP.
  **Fixed (2026-11-25):** SVI: after each engine batch the client checks the socket with `poll()` (zero timeout); a waiting
  STOP (or a closed connection) ends the range at once. SVJ: the abandoned range is not reported (the server has stopped).
  Test (M5, 28 bits, ~10 s ranges, neon + scalar clients): PPM, scalar found the hit and the neon client exited 0.03 s after
  the server (after 58.7e6 of its 316e6 counters); PNG, neon found it and the scalar client exited 0.01 s after (65.0e6 of
  189e6). Before: up to ~10 s.

**To do:** run across machines (server on one, clients on the M5 + ThinkPad + Guilherme's PC); the machine name is
`unknown CPU` on macOS (no `/proc/cpuinfo`), so the CSV shows the client's label to tell machines apart.

**Update (2026-11-25), after `main` gained the CUDA engine and the PNG/GZIP front-ends:**
- The server + clients commit was rebased onto `main` (decision MA: rebase, it was never pushed); conflicts in `.gitignore`,
  `makefile`, `search_tests.c` and this file were resolved by keeping both sides.
- NC: the job gained per-digit CRC tables (J2/J3: `crc_fast`, `crc_const`, `crc_digit[]`). They are not sent: the client
  calls `job_prepare_crc_digits()` (the same function the front-ends use) after `job_from_text()`. Without this the clients
  were still correct but used the slower byte-by-byte CRC.
- Section 7 of `search_tests` also covers the PNG and GZIP front-end jobs, compares the rebuilt CRC tables, and walks 1000
  counters with the odometer (`next_nonce`, which has its own CRC update with the tables). Checked on purpose: no rebuild →
  FAIL; a wrong entry the counters use → FAIL (an entry they never use, e.g. digit 3 of the first byte, is caught only by
  the table comparison). `make test` → `ALL 69 CHECKS PASSED` on the M5.
- Server CSV: same 16 columns as `sha1_search -B` now (`BENCH_CSV_HEADER`, `csv_upgrade_header()` from `aad_bench.h`).
- macOS machine name: `machine_name()` (`aad_bench.h`) reads `machdep.cpu.brand_string` with `sysctlbyname()` when there is
  no `/proc/cpuinfo` → `Apple M5 (10 cores)` in `sha1_search -B`, the client and the server CSV. Linux code unchanged.
- 24 bits, server + neon + scalar clients: PNG → counter 23543423, GZIP → counter 20223276, both byte-identical to the
  `sha1_search` output; PNG: `parse_png` good CRC on every chunk (client used the per-digit tables); GZIP: `gzip -t` OK and
  `gzip -dc` gives the original PPM.
- 32 bits, PNG, 2 clients on the M5 (on battery, Low Power Mode off): counter 10888326809 in 225.1 s (unlucky: 2.5x the
  expected attempts), `parse_png` good CRC, total 2.84e9 attempts/min = 99.6 % of the clients' sum (1.78e9 + 1.08e9).
- Hit order (SVF): the saved hit is the first one REPORTED, not the smallest counter. In this run the neon client also found
  10817045105 (Guilherme's `omp` hit, the smallest), 7.4 s into its range, but the scalar client reached 10888326809 only
  1.7 s into its own range and reported first. Both are valid 32-bit hits; no range was skipped (client logs checked).

**Across 2 operating systems (2026-11-25):** no second machine was available (no ThinkPad), so the second client ran in a Linux
container on the M5 (OrbStack, Docker image `gcc:14`, Linux aarch64, gcc 14.4), with its own network stack, connecting to the
Mac's Wi-Fi address (192.168.63.55) like a separate machine would. Same CPU, so this proves the protocol and the Linux build,
not extra hardware.
- Linux build of the current `main` (copy of the project in the container): `make all` with `-fopenmp`, no warnings;
  `make test` → `ALL 89 CHECKS PASSED` (4 engines: scalar, neon, omp, omp_scalar).
- 32 bits, PNG, server on macOS + `neon` client on macOS + `neon` client on Linux (1 core each, on AC power): counter
  10888326809 found by the Mac client in 357.7 s total, `parse_png` good CRC, same file as before; the Linux client rebuilt the
  CRC tables ("CRC (per-digit tables)"). Per client: Linux 7.9e8, Mac 1.04e9 attempts/min (both lower than the 1.8e9 of one
  neon core alone: the container's VM and the Mac client share the same chip). The Linux client also found 10817045105
  ("HIT reported", range stopped early); the Mac client's report reached the server first. Coverage rebuilt from both client
  logs (72 ranges): the only gap is the unsearched rest of that stopped range (2.1e6 counters), as designed.
- Still to do: a second real machine (Guilherme's PC, or Dinis's RTX 4090 with a `cuda` client). Done 2026-11-30, below.

**Across 2 real machines (2026-11-30):** server on the Apple M5 (macOS); client on André's laptop (Intel Core Ultra 7 255H,
16 cores, Linux, `-e omp_hybrid`) over the local network; in one run also a client on the Mac (`-e omp`). Current `main`:
`make test` → `ALL 219 CHECKS PASSED` on the M5 before the run. Server: `./sha1_server -o net_hits/... -c results.csv
-m net-2machines FILE` (PDF with `-s 5000000000`, so it does not find the teacher's counter; `-o` so the official
`examples/*_final.*` files are not overwritten). Rows in `results.csv` with label `net-2machines` (the laptop client's rows
have label `-`: started without `-m`).

| file | clients | time to the hit | laptop client, attempts/min | hit file (SHA1 ends in 00000000) |
|---|---|---|---|---|
| PPM | laptop | 2.0 s | 4.16e10 | `net_hits/frame.ppm` |
| PDF | laptop | 4.1 s | 3.59e10 | `net_hits/deti.pdf` |
| PNG | laptop | 17.6 s | 3.70e10 | `net_hits/frame.png` |
| GZIP | laptop | 15.9 s | 4.48e10 | `net_hits/frame.ppm.gz` |
| PPM, from counter 3000000000 | laptop + Mac | 2.7 s of searching | 4.16e10 | `net_hits/both.ppm` |

- Every hit was checked by the server (full SHA1) and again here with `shasum`; the files are still valid: `gzip -t` OK,
  the PNG and PPM decode (ffmpeg), the PDF differs from the template only in the 12 comment digits, `both.ppm` from the
  original frame in 18 bytes (lowest bits).
- The laptop searched at its local speed (`omp_hybrid` 4.32e10 on the PPM in `sha1_search -B`), so the protocol costs nothing
  measurable at these range sizes (~10 s).
- Laptop + Mac in one search: both connected and got ranges, but the Mac client only finished its first range (the one that
  measures its speed: 1.7e7 counters in 0.13 s, 7.7e9 attempts/min) before the laptop's hit; the laptop is ~5x faster, and a
  32-bit hit at ~5e10 attempts/min takes ~5 s on average.
- A client dropping out was not run across the 2 machines; the redo list (SVE) was checked the same day on the M5 alone:
  2 `neon` clients, one killed (SIGTERM) after 12 s → server: "client 1 (leaves) disconnected: counters 3320803306 + 56453603
  will be searched again"; the other client got that range in 2 pieces (53863857 + 2589746 = 56453603), then new counters
  from 3377256909 = 3320803306 + 56453603 (no gap). Note: a background job in a non-interactive shell ignores SIGINT, so
  Ctrl-C has to be simulated with SIGTERM in scripts; a real Ctrl-C in a terminal works.
- With `metal` on the Mac a hit comes in 1-7 s (all 4 formats, rehearsal), before a second machine does more than its first
  measuring range; for a run where both machines matter, use CPU engines or a harder search.

**M5 speed note:** the same programs ran 2.2–2.6x faster during these tests (scalar 1.13e9, neon 1.93e9 attempts/min,
`-B 3 -r 3`, on battery, Low Power Mode off) than in the 2026-11-22 runs and the PPM run of this morning (power state not
recorded then). The neon/scalar ratio is the same (1.7x). M5 numbers need report runs with the power state recorded.

### Group 1: PPM front-end (finished, 2026-11-23)

**What:** the minimal PPM front-end of step 5 (decisions L1, M2) becomes the finished Group 1 task: "valid PPM with hit".

**How:**
- `prepare_ppm()` now follows exactly the header rule of the teacher's `read_ppm_file()` (`aad_ppm.h`): `P6`, width, height,
  `255`, then exactly one `'\n'` (before: any white-space character was accepted there). `<ctype.h>` is no longer needed.
- `search_tests` section 5 gained a check: example PPM + counter 1150101451 → `hash[4] == 0`, the saved file is read by the
  teacher's `read_ppm_file()`, same width/height, and the only RGB bytes that differ are in the last 42 (the nonce) and differ
  only in the LSB. The "bad files" check also rejects a space instead of the `'\n'` after `255`.
- `aad_ppm.h` added to `SEARCH_HEADERS` in the makefile (it is now included by `search_tests`).

**Decisions:**
- PPA: same header rule as the teacher (no `#` comments, max value 255, `'\n'` after it): every file we accept or write is also
  read by the course code. Full netpbm spec not supported.
- PPB: validity proven by a test with the teacher's reader (automatic, every `make test`), not only by opening the image by hand.
- PPC: a real 32-bit run with `neon` on the M5 recorded in Results.

**Test:** `make test` → `ALL 40 CHECKS PASSED` (M5). The new check was shown to fail on purpose with: a wrong counter, a changed
byte outside the nonce, and a changed second-lowest bit inside the nonce. Real run: `./sha1_search -e neon examples/example_frame_001.ppm`
→ counter 1150101451 in 79.6 s, `shasum` = `c8577147ed9038976bfa23b9fba717f600000000`; 20 bytes differ from the original, all in
the last 42; macOS `sips` converts it to PNG (195 x 195) and it looks the same as the original.

### Group 1: CPU benchmark with energy (Guilherme, 2026-11-24)

**Setup:** i7-12700H (6 P + 8 E cores, 20 threads), on AC, `tuned` profile `throughput-performance`, Discord and other
heavy apps closed, RAPL made readable with `sudo chmod a+r .../energy_uj`. Shortened protocol to save time: `-B 10 -r 3`
(3 x 10 s after 1 s warm-up, median) per engine and format; scaling `-B 5 -r 3`. Label `i7-12700H-perf` in `results.csv`.
Watts = whole CPU package (includes idle cores, not only this program).

| Format | Engine | Attempts/min | x scalar | W | Attempts/J | x scalar (J) | Expected s per 32-bit hit |
|---|---|---|---|---|---|---|---|
| PPM | scalar | 1.11e9 | 1.00 | 26.4 | 6.97e5 | 1.00 | 233 |
| PPM | avx | 1.62e9 | 1.47 | 27.0 | 1.00e6 | 1.44 | 159 |
| PPM | avx2 | 2.78e9 | 2.51 | 26.6 | 1.74e6 | 2.50 | 93 |
| PPM | omp_scalar | 7.02e9 | 6.34 | 53.1 | 2.20e6 | 3.16 | 37 |
| PPM | omp | 1.62e10 | 14.6 | 45.3 | 5.94e6 | 8.52 | 16 |
| PDF | scalar | 1.11e9 | 1.00 | 22.9 | 8.06e5 | 1.00 | 232 |
| PDF | avx | 1.74e9 | 1.57 | 26.9 | 1.08e6 | 1.34 | 148 |
| PDF | avx2 | 3.08e9 | 2.78 | 28.4 | 1.81e6 | 2.24 | 84 |
| PDF | omp_scalar | 7.14e9 | 6.43 | 53.1 | 2.24e6 | 2.78 | 36 |
| PDF | omp | 1.74e10 | 15.7 | 45.0 | 6.43e6 | 7.98 | 15 |
| PNG | scalar | 1.03e9 | 1.00 | 23.3 | 7.36e5 | 1.00 | 251 |
| PNG | avx | 1.67e9 | 1.63 | 29.0 | 9.62e5 | 1.31 | 154 |
| PNG | avx2 | 2.46e9 | 2.39 | 28.8 | 1.42e6 | 1.93 | 105 |
| PNG | omp_scalar | 6.77e9 | 6.59 | 53.1 | 2.13e6 | 2.89 | 38 |
| PNG | omp | 1.46e10 | 14.2 | 45.1 | 5.40e6 | 7.34 | 18 |
| GZIP | scalar | 1.14e9 | 1.00 | 26.8 | 7.08e5 | 1.00 | 226 |
| GZIP | avx | 1.85e9 | 1.62 | 28.4 | 1.09e6 | 1.53 | 140 |
| GZIP | avx2 | 3.32e9 | 2.91 | 30.9 | 1.79e6 | 2.52 | 78 |
| GZIP | omp_scalar | 7.18e9 | 6.30 | 53.1 | 2.26e6 | 3.19 | 36 |
| GZIP | omp | 1.74e10 | 15.3 | 45.1 | 6.45e6 | 9.10 | 15 |

**OpenMP scaling** (`omp` on PPM, `OMP_NUM_THREADS`, not pinned):

| Threads | 1 | 2 | 4 | 8 | 12 | 16 | 20 |
|---|---|---|---|---|---|---|---|
| Attempts/min | 2.99e9 | 5.52e9 | 9.50e9 | 1.25e10 | 1.49e10 | 1.60e10 | 1.62e10 |
| Speedup vs 1 thread | 1.00 | 1.85 | 3.18 | 4.19 | 4.97 | 5.36 | 5.42 |
| W | 30.5 | 39.7 | 48.0 | 44.9 | 45.2 | 45.2 | 45.2 |
| Attempts/J | 1.64e6 | 2.32e6 | 3.30e6 | 4.65e6 | 5.49e6 | 5.91e6 | 5.98e6 |

**Reading:**
- SIMD: avx 1.5-1.6x and avx2 2.4-2.9x scalar, far from the ideal 4x / 8x (per-lane odometer + nonce-word copy, see the
  SIMD section); the same watts, so attempts/J grows like the speed. PNG gains least (CRC per attempt is scalar work).
- OpenMP: power stays near 45 W from 4 threads on (package power limit), so clocks drop as threads are added: 20 threads
  give 5.4x one thread, not 20x; E-cores and the 2nd hyperthread of a P-core add little (12 -> 20 threads: +9 %).
  But more threads at the same 45 W is pure efficiency gain: attempts/J rises 3.6x from 1 to 20 threads.
- Best CPU result: omp, 1.6-1.7e10 attempts/min, ~6e6 attempts/J, ~15-18 s per 32-bit hit; 8-9x scalar in attempts/J.
- omp_scalar burns more (53 W) than omp (45 W) for 2.3x less work: SIMD is the cheapest way to more speed.
- Not done: Power Saver / battery comparison; 60 s runs (10 s runs were stable: run-to-run spread ≤ 3 %, except avx PPM and avx2 PDF ~7 %).

### Group 1: NEON on Apple M5 (status check, 2026-11-22)

**What:** the `neon` instance of `DEFINE_SIMD_ENGINE` was compiled but never run; it was tested on an Apple M5 (arm64, 10 cores).

**Build problem found:** `make` / `make test` fail on macOS: Apple clang rejects `-fopenmp` (added to `SEARCH_CFLAGS` with the
OpenMP engines). Workaround used for this check (OpenMP engines left out):
`make test SEARCH_CFLAGS='-march=native -Wall -Wextra -Wshadow -Werror -O3'`.
To fix: build OpenMP only where it is supported (e.g. Homebrew `libomp` with `-Xpreprocessor -fopenmp -lomp`, or detect the
compiler in the makefile). Not fixed yet.

**Fixed (macOS build, 2026-11-22):** the makefile now has a block that only applies on macOS (`uname -s` = `Darwin`).
With Homebrew `libomp` (`brew install libomp`) it builds OpenMP as `-Xpreprocessor -fopenmp` + `-lomp`; without it,
`-fopenmp` is removed and the `omp` engines are left out (they are already behind `#ifdef _OPENMP`). On Linux nothing changes:
`make -n` gives the same `cc` commands as before. Plain `make` and `make test` now work on the M5 (`ALL 39 CHECKS PASSED`).
Not tested yet: the `libomp` path (not installed on the M5). **Tested 2026-11-25** (see Group 1: OpenMP on the Mac).

**Test:** `ALL 39 CHECKS PASSED` (scalar + neon: neon = scalar on the 1-chunk PPM, the 2-chunk PPM and the PDF, also on the
awkward range of 1000003 counters from 777). `./sha1_search -e neon -z 24 examples/example_frame_001.ppm` → counter 5302264
(same as avx/avx2), `shasum` = `f42c909823b51f6e62e662dd404badee9d000000`.

**Speed (Apple M5, `-B 5 -r 3`, quick runs, power mode not recorded):** scalar 6.93e6/s, neon 1.23e7/s (**1.77x**).
The benchmark prints `unknown CPU` (no `/proc/cpuinfo` on macOS) and energy `NA` (no RAPL; macOS would need `powermetrics`).
