# AAD_A1: Group 2 (GPU line), details

Moved from `PROGRESS.md` on 2026-11-25, text unchanged; the short status is in [PROGRESS.md](../PROGRESS.md).

## Group 2: GPU line

| Task | Type | Status | Who | Notes |
|---|---|---|---|---|
| PNG front-end | mandatory | ✅ `prepare_png` (branch `png-frontend`) | Group 2 | `counter` tEXt chunk before IEND, 12 decimal digits + leading-'0' filler putting the digits at byte 27 of the tail chunk, the latest for 1 chunk, so the CUDA fast kernel precomputes more rounds (PNA), existing chunk reused (PNB); `job_enable_crc()` now precomputes the CRC up to the first nonce byte; J2: CRC linear, so CRC = const ^ one table entry per digit (`crc_digit[]` in the job, built once); J3: `next_nonce` XORs out the old / in the new entry of the changed digits only (usually 2 lookups). PNG speed before → after (Ultra 7 255H, 3 x 5 s): scalar 4.36e8 → 5.76e8, avx2 9.14e8 → 1.38e9, omp 1.03e10 → 1.45e10 attempts/min (PPM without CRC: 6.34e8, 1.58e9, 1.64e10); tests 5c (reproduces the teacher's final PNG byte by byte, tables = byte-by-byte CRC) |
| Extra file type front-end | mandatory | ✅ GZIP, `prepare_gzip` (branch `png-frontend`) | André | `.gz`/`.tgz`: an EMPTY member appended (RFC 1952 allows several), its header comment = 12 decimal digits; `zcat` output unchanged and no CRC to update (CRC of no data = 0); leading-'0' filler putting the digits at byte 32 of the tail chunk, the latest for 1 chunk (GZA); our member reused if already there (GZB); MTIME 0, OS 255, empty deflate `03 00`; only magic bytes checked, tests 5d run `gzip -t` + `zcat`/`cmp` (GZC); note: `gzip -l` reads only the last member, so it shows CRC 0 and size 0 |
| CUDA engine | mandatory | ✅ all 4 formats on fast kernels (RTX 4090: PPM 2.50e12, PDF 2.44e12, PNG 2.21e12, GZIP 2.35e12 attempts/min; after the PNG/GZIP digits were moved later (2026-11-25): PNG 2.32e12, GZIP 2.53e12; RTX 5060 Laptop GPU (André's Core Ultra 7, 2026-12-01): 4.8..5.1e11) | Dinis | `aad_engine_cuda.h`, `aad_search_cuda_kernel.cu`; registered as `cuda` with `make CUDA=1`; same hits as scalar in `search_tests`; details below |
| CUDA tuning | recommended | ✅ `cuda_tune`, `make cuda_blocks`, `make cuda_variants`; v1 → final +40 % on the PPM | Dinis | 512 counters/thread, batch 2^30, 128 threads/block; ncu: integer ALU 96 % busy, 557 instructions per attempt (PPM) |
| MPI | recommended | ✅ `sha1_mpi.c` (branch `mpi`) | André | rank 0 broadcasts the job; interleaved slots of 2^30 counters; hits checked with a full SHA1 and saved by rank 0, STOP to all, no rank ever waits; `-B` benchmark (CSV like `sha1_search -B`), `-T` test mode (`make mpi_test`); `-E` engine per rank, e.g. GPU + CPU; see the MPI section below; RTX 4090 server, `-E cuda,omp` (2026-11-30): PPM 2.55e12 = +1.8 % over cuda alone, other formats -1.9..-0.1 %; Core Ultra 7 + RTX 5060 Laptop, `-E cuda,omp_hybrid` (2026-12-01): -3.9..-4.7 % on all 4 formats ([results](results.md)); MPI on 2 machines not done (team decision) |
| WebAssembly ± SIMD | recommended / optional | ✅ `scalar`, `wasm_simd` (4 lanes), `wasm_simd8` (8 lanes) in a browser page with one Web Worker per core | Dinis | `wasm/`, `aad_engine_wasm.h`, `make wasm` / `wasm_serve` / `wasm_test`; laptop Chrome 7.93e9, Firefox 7.85e9 attempts/min (68 % of native `omp`); 3 phones; 32-bit hit in the browser; details below |
| SHA hardware instructions | optional | ✅ x86 SHA-NI + ARM SHA1, `aad_engine_shani.h` (branch `shani`); ARM speed measured on the Apple M5 (Rafael): `omp_armsha` = all cores x `armsha_x8`, 2.1-2.4x `omp` (NEON) | André | intrinsics (SA); N = 1/2/4 attempts interleaved, lane ranges like the SIMD engines (SB); fast path for 1 tail chunk with every changing byte at offset >= 32: rounds 0-7 once per piece of counters (radix^digits at >= 32; whole range for GZIP, 10^7 for PNG) and the last 4 rounds skipped since hash[4] = midstate[4] + ROTATE(A76,30) (SC); generic path otherwise, e.g. the PDF (digits at 16) and 2-chunk PPMs (SD); compiled only with `__SHA__` (SE); SF: SHA instructions have no VEX form, so mixing them with 256-bit AVX code costs ~100x (3.8 us per attempt, seen when the compiler inlined the loop into main()): `vzeroupper` before the loops + `noinline`, checked with objdump (no ymm after vzeroupper); Core Ultra 7 255H, 1 P-core (3 x 3 s): shani_x2 1.6..2.2e9 vs avx2 2.4..3.1e9 attempts/min; but per E-core shani_x2 4.2e9 vs avx2 2.3e9 (LP E-core 2.3e9 vs 1.0e9), so with all 16 cores omp_shani 3.2..3.5e10 vs omp 2.1..2.5e10 (+40..55 %) on PPM/PNG/GZIP, PDF 2.2e10 vs 2.5e10 (generic path); i7-1355U (2P+8E, 2026-11-30, 3 x 60 s with energy, [results](results.md)): 1 P-core shani_x2 0.48x avx2, 1 E-core 1.74x; all cores omp_shani 1.11..1.19x omp on PPM/PNG/GZIP at half the power (2.2..2.4x attempts/J), PDF 0.74x; tests: shani_update = sha1_update (10000 random), every engine across a digit carry (6b), fast path selection (6c); a mutation (no recompute per piece) is caught by 12 checks; SG (2nd commit): the 128-bit reload of words just written by `next_nonce` with 32-bit stores stalled (no store forwarding), now four 32-bit loads: E-core shani_x2 14.1 -> 11.1 ns per attempt (4.2e9 -> 5.5e9 attempts/min), P-core unchanged (P-cores are limited by the SHA unit itself, ~26 ns for 17 groups); a register counter would add at most ~4 % (measured ceiling) so it was not done; SH: `omp_hybrid` picks avx2 on P-cores and shani_x2 on E-cores per OpenMP piece (CPUID leaf 0x1A, only on hybrid CPUs); all 16 cores (3 x 5 s): PPM 4.32e10, PDF 3.60e10, PNG 3.81e10, GZIP 4.67e10 attempts/min = 1.5..1.9x omp (AVX2); SI (3rd commit): ARM SHA1 (crypto extension: `vsha1c/p/m` = 4 rounds with choose/parity/majority, K added to W by us, `vsha1h` = E as a 32-bit value, `vsha1su0/su1` = schedule, natural lane order) shares the whole engine (fast path, lanes, generic path) through per-processor HW_* step macros; engines `armsha`, `armsha_x2`, `armsha_x4`, `armsha_x8` (ARM has 32 vector registers) and `omp_armsha` (x2 until measured); only with `__ARM_FEATURE_SHA2` (Apple M, Pi 5; not Pi 4); correctness checked here with an ARM cross-compiler and qemu (see below) |
| Energy: GPU | recommended | ✅ NVML in `aad_bench.h`; power-limit sweep 450 → 200 W | Dinis | GPU watts via NVML (`dlopen`, `NA` without NVIDIA); CPU+GPU attempts/J; 3 new CSV columns; RTX 4090 ≈ 1.0e8 attempts/J |

### Group 2: CUDA engine (Dinis, 2026-11-21..23)

**What:** the mandatory CUDA engine (`-e cuda`), tuned on an RTX 4090 (sm_89, CUDA 13.1, i9-10940X host), with fast kernels
for every file type we have (PPM, PDF, PNG, GZIP) and GPU energy in the benchmark.

**How (in the order it was built):**
- **Step 0:** teacher's `sha1_cuda_test` builds with CUDA 13 (`cuCtxCreate` extra argument, guarded by `CUDA_VERSION`).
- **Step 1 (`cuda_step1`):** one attempt per thread; the job in `__constant__` memory (`c_job`, `cuModuleGetGlobal`);
  GPU hashes of 2^16 counters = `job_hash()` on the CPU.
- **Step 2 (`cuda_step2`):** each thread searches `per_thread` consecutive counters (`write_nonce` once, then the odometer);
  hits with `atomicAdd`; the teacher's `cuda_data_t` allows 4 kernel arguments, so a launch stores at most `CUDA_MAX_HITS` (256).
- **Step 3 (`search_cuda`, `aad_engine_cuda.h`):** the engine interface (lazy CUDA init, job copied only when it changes);
  `make CUDA=1` registers `cuda`, so `sha1_search`, `search_tests` and the benchmark use it like any CPU engine.
- **Step 4 (tuning):** `cuda_tune FILE [SECONDS] [CSV|-] [quick]` (per_thread x batch sweep, generic vs fast, registers and
  blocks/SM); `make cuda_blocks` (block size x register limit); NVML GPU energy in `aad_bench.h`.
- **Step 5 (fast kernel, 1 tail chunk):** the words before the first changing nonce word (NK) are the same for all of a
  thread's counters, so rounds 0..NK−1 run once per thread; rounds 76..79 are skipped (`hash[4] = midstate[4] + ROTATE(a_76,30)`);
  NK is a template parameter (16 copies of the unrolled loop, a `switch` picks one).
- **C (window counter):** the changing digits live in the 4 words NK..NK+3, in registers, as one 128-bit number with each digit
  byte = digit + (256 − radix): +1 is a plain 128-bit addition (carries move by themselves), wrapped bytes are fixed with a
  zero-byte test; no run-time-indexed `tail[]` any more (registers 96 → 79, 5 → 6 blocks/SM).
- **B, D:** schedule XORs the thread-constant words first (the compiler hoists them out of the loop); hit test `(a & m2) == t2`
  without the addition. Switchable (`-DCUDA_OPT_B=0`, `-DCUDA_OPT_D=0`), measured with `make cuda_variants`.
- **One NK per warp:** each warp uses the smallest NK of its 32 threads (`__reduce_min_sync`): with one NK per thread, PDF
  warps (radix 10) ran two copies of the loop one after the other (1–2 threads per warp cross a multiple of 1000).
- **Step 8 (PNG, `search_cuda_fast_crc_kernel`):** the CRC sits right after the nonce, inside the window; it is kept in a
  register and updated with André's per-digit tables (J2), copied to shared memory per block: the last m digits wrapped and
  the one before went up, so `crc ^= w_tab[m] ^ x_tab[digit][new value]` (2 shared reads, the same work in every thread).
- **Any NVIDIA GPU:** `CUDA_ARCH` detected with `nvidia-smi` (sm_75 if there is no GPU, override as before); the kernel file is a
  fatbin with SASS for `CUDA_ARCHS` plus PTX, so newer GPUs (RTX 5090 = sm_120, CUDA ≥ 12.8) can load it; `make CUDA=1
  CUDA_PER_THREAD=... CUDA_BATCH=...` for another GPU's `cuda_tune` values; `AAD_CUDA_KERNEL=path` to run from another folder.
- **Host robustness:** a launch with more than 256 hits is searched again in halves when the caller has room (low `-z`); hits
  returned in increasing order (`sha1_search` reports `hits[0]`); launches split at 2^36 counters; block size must be a
  multiple of 32 (compile-time check).

**Decisions:**
- CU1: driver API and the teacher's `aad_cuda_utilities.h`, like the course examples.
- CU2: contiguous range per thread (512 counters) + odometer: divisions once per thread, and only the low digits change, which
  is what makes NK and the window possible (1 counter per thread was 3–6x slower).
- CU3: job in `__constant__` (read by every thread, same address), hit counter with `atomicAdd` (hits are rare).
- CU4: kernel choice on the host: `fast` (1 chunk, no CRC: PPM, PDF, GZIP), `fast_crc` (1 chunk, CRC after the nonce, tables
  available: PNG), generic `search_cuda_kernel` for anything else (several chunks, other layouts): always correct.
- CU5: correctness first on the CPU: the `.cu` file compiles as C++ with the CUDA keywords stubbed, and every kernel is compared
  with `search_scalar` on 6000 random jobs (radix 2..256, random bases, counters near carries, 2086 with a CRC, NK lowered at
  random like a mixed warp) and on the real PNG, GZIP, PDF and PPM jobs; deliberately broken versions must fail.
- CU6: tuning decided by measurements on the GPU (`cuda_tune`, `make cuda_blocks`, `make cuda_variants`, ncu), not by guesses:
  E (copy back only existing hits) and J (`__launch_bounds__` with 7–8 blocks/SM) gave nothing and were removed.

**Results (RTX 4090, 450 W limit, 3 x 60 s median, `results.csv`; raw output in [`cuda_results/`](../cuda_results/): `final_bench.txt`, `final_quick.txt`):**

| File | Kernel | Attempts/min | GPU W | Attempts/J (GPU) | fast vs generic | Rounds/attempt |
|---|---|---|---|---|---|---|
| `example_frame_001.ppm` | fast | 2.501e12 | 409 | 1.02e8 | +36.1 % | 68 (NK 8) |
| `deti_4_2_37_original.pdf` | fast | 2.443e12 | 398 | 1.02e8 | +35.3 % | 70 (NK 6) |
| `example_frame_001_original.png` | fast_crc | 2.206e12 | 397 | 9.27e7 | +29.3 % | 74 (NK 2) + CRC |
| `example_frame_001.ppm.gz` | fast | 2.354e12 | 395 | 9.94e7 | +30.5 % | 74 (NK 2) |

Expected time per 32-bit hit: 2^32 / 4.2e10 per s ≈ 0.1 s. CPU energy on this server is not usable (RAPL reads 1.2 W, also with
`turbostat`), so only GPU energy is reported.

Speed of each step on the PPM (same day, back to back; `versions_*.csv`, `results.csv`):

| Version | Attempts/min | Step |
|---|---|---|
| v1 first CUDA engine | 1.788e12 | |
| v2 tuned 512 / 2^30 | 1.832e12 | +2.5 % |
| v3 fast kernel, NK = 0 | 1.892e12 | +3.3 % |
| v4 fast kernel, NK per thread | 1.978e12 | +4.6 % |
| C window counter | 2.466e12 | +21–25 % |
| B + D | 2.508e12 | +1.7 % |
| final (one NK per warp, PNG kernel) | 2.501e12 | same (within noise) |

Total +40 %. Block size (64..1024) and register limits: within noise (1024 slower, spills); 128 kept.

Power limit (`nvidia-smi -pl`, `cuda_results/power.csv`, v4 kernel): 450 W 100 % speed / 100 % attempts/J, 350 W 95 % / 115 %,
300 W 91 % / 128 %, 250 W 85 % / 143 %, 200 W 69 % / 147 %.

**Evidence (final kernels, in [`cuda_results/`](../cuda_results/): `ncu_final_*.txt`, `sass_counts_final.txt`, `resources_final.txt`, `dmon*.log`):**
- ncu: compute (SM) throughput 96 %, the integer ALU is the busiest pipeline (96 %), memory 0 % (PPM) / 1.5 % (PNG): the
  kernels are limited by integer instructions, so only fewer instructions can make them faster (occupancy is not the limit).
- Instructions per attempt (thread instructions / 2^30): 557 (PPM) — about the SHA1 minimum: 68 rounds x 5 + 60 schedule
  words x 3 = 520, + ~30 window counter + hit test; 631 (PNG): +6 rounds (nonce at byte 0) and ~26 for the CRC.
- SASS: ROTATE = 1 `SHF`, F1..F4 and the XORs = `LOP3`, 5-term adds = 2 `IADD3`; no local memory (`LDL`/`STL` 0); the CRC
  tables are read with `LDS` (shared memory). 80 registers (fast), 87 (fast_crc), 0 bytes stack.
- dmon: power 403 → ~424 W, 72 → 82 °C, SM clock 2640 → 2580 MHz (PPM); PNG run after the others: at the 450 W limit for 3 s,
  then 76 → 82 °C and 2595 → 2445 MHz. Run-to-run drift (run 1 is always the fastest) is the boost clock dropping with heat.

**Test:** `make test` with `CUDA=1` on the RTX 4090 (every engine, `cuda` included, finds exactly the scalar hits); CPU
simulation as in CU5.

**Run:** `export CUDA=1 && make && make test`, then `./sha1_search -e cuda FILE` or `make bench ENGINE=cuda LABEL=...`;
`make cuda_tune && ./cuda_tune FILE 3 - quick` shows the kernel used and fast vs generic.

**Still possible:** nonce placed later in its 64-byte chunk by the PNG/GZIP front-ends (more rounds computed once per thread,
up to ~+10 %); a fast path for jobs with several tail chunks (none of our formats needs it).

### Group 2: WebAssembly (Dinis, 2026-11-25..27)

**What:** the search engine compiled to WebAssembly (Emscripten 7.0.1, `emcc -O3`), with and without WebAssembly SIMD,
run in a web page (`wasm/index.html`) on any device with a browser: laptop (Chrome, Firefox) and phones.

**How (in the order it was built):**
- **Step 1 (64-bit types):** in 32-bit WebAssembly `long` has 32 bits, so the teacher's `u64_t` / `s64_t` were 32 bits (the
  counters wrapped at 2^32); `aad_data_types.h` uses `long long` only when `__wasm32__` is defined (native builds unchanged).
- **Step 2 (engines, `aad_engine_wasm.h`):** the common SHA1 code with GCC/Clang generic vectors of `u32_t`; with `-msimd128`
  the compiler turns them into SIMD128 instructions: `wasm_simd` (4 lanes, 1 vector) and `wasm_simd8` (8 lanes, 2 vectors,
  more independent work per round), both made with the same `DEFINE_SIMD_ENGINE` as avx/avx2/neon, so `write_nonce`, the
  odometer and the hit test are the common ones; registered in `aad_engines.h` under `__wasm_simd128__`.
- **`search_tests` portable:** stderr silenced with `dup`/`dup2` (assigning `stderr` only compiles with glibc); under
  Emscripten the two checks that run other programs (`sha1sum`, `gzip -t`) are skipped, everything else runs.
- **Step 3 (page):** `wasm/aad_wasm.c` exports a small C interface (`aad_prepare`, `aad_search`, `aad_hit`, `aad_save`, ...);
  the file goes into Emscripten's in-memory file system and the usual front-ends (`prepare_*`) build the job. `aad_worker.js`
  runs one module per Web Worker; worker i of n takes batches i, i+n, i+2n, ... of the engine's batch size. The page picks
  the SIMD or the plain build (`WebAssembly.validate` on a SIMD instruction), shows the live rate, keeps a results table,
  exports it as CSV, and on a hit offers the modified file for download (checked again with a full SHA1 in C first).
- **Benchmark mode:** runs for a fixed time and does NOT stop at a hit (early rows were cut short by the PPM hit at counter
  1150101451 and were redone); the first 2 s are a warm-up (JIT tiers, thread start) and are not counted.

**Decisions:**
- WA1: `long long` guard in the teacher's types file instead of changing every use: one place, native code identical.
- WA2: generic vectors instead of `wasm_simd128.h` intrinsics: the engine is the same source as the CPU SIMD engines.
- WA3: plain Web Workers with no shared memory (each has its own module and copy of the job, only counters and hits are sent):
  no `SharedArrayBuffer`, so no special HTTP headers (COOP/COEP); `python3 -m http.server` (`make wasm_serve`) is enough, and
  phones on the same network open `http://<PC IP>:8000/wasm/` (the clipboard is blocked there, so the CSV is also in a text box).
- WA4: two builds, `aad_wasm_simd.js` (`-msimd128`) and `aad_wasm.js` (no SIMD, `scalar` only), for browsers without SIMD.
- WA5: tests run as WebAssembly too (`make wasm_test`, node): the engines in the browser are checked, not only the native ones.

**Test:** `make wasm_test` (node): 87 checks pass (`wasm_simd` and `wasm_simd8` find exactly the scalar hits on every format;
`sha1sum` and `gzip -t` skipped); native `make test` 124 checks after merging `main`. In node, every engine gives the same
hits and every saved file has the right SHA1. In the browser: 24-bit PNG hit with all chunk CRCs good; 32-bit PPM hits below.

**Results (PPM, `example_frame_001.ppm`, 32 bits; raw rows in `wasm/results_browser.csv`):**

Laptop i7-1355U (2 P-cores + 8 E-cores, 12 threads), Ubuntu, same machine as the native rows `laptop-native` in `results.csv`:

| Engine | Workers | Chrome 157 | Firefox 159 | Native, same laptop (60 s) |
|---|---|---|---|---|
| scalar | 12 | 3.74e9 | 3.37e9 | scalar, 1 thread: 9.23e8 |
| `wasm_simd` (4 lanes) | 12 | 7.78e9 | **7.85e9** | avx2, 1 thread: 2.38e9 |
| `wasm_simd8` (8 lanes) | 12 | **7.93e9** | 6.41e9 | omp (12 threads x avx2): 1.16e10 |
| `wasm_simd8` | 1 | 1.19e9 | 1.18e9 | |

(attempts/min; 12 workers: 60 s runs, 1 worker: 30 s)

- One core: Chrome and Firefox are equally fast (1.19e9 vs 1.18e9): both compile the WebAssembly equally well.
- All cores: Chrome is fastest with 8 lanes, Firefox with 4 lanes (Firefox `wasm_simd8` −18 %, not investigated).
- SIMD: 2.1x scalar (Chrome), 2.3x (Firefox).
- vs native: best browser 7.93e9 = 68 % of native `omp` (1.16e10); one core 1.19e9 = 50 % of native avx2 (8-lane AVX2
  registers vs 4-lane SIMD128). Expected time per 32-bit hit in the browser: 2^32 / 7.93e9 per min ≈ 33 s (native ≈ 22 s).

Scaling in Chrome (`wasm_simd8`, 30 s runs; 6 workers: 20 s):

| Workers | 1 | 2 | 4 | 6 | 8 | 12 |
|---|---|---|---|---|---|---|
| Attempts/min | 1.19e9 | 2.37e9 | 3.84e9 | 5.33e9 | 6.82e9 | 7.87e9 |
| Speed-up | 1.0 | 1.99 | 3.22 | 4.47 | 5.72 | 6.60 |

Linear on the 2 P-cores, then less per worker: workers 3–4 share the P-cores (hyper-threading), the rest run on E-cores.

Phones (Chrome on Android, Safari on iOS; 8 workers on Android, 4 on the iPhone; ~20 s runs):

| Phone | scalar | `wasm_simd` | Note |
|---|---|---|---|
| Nothing Phone (1) | 1.72e9 | 2.30e9 | |
| Samsung Galaxy S24, normal mode | 2.56e9 | 3.82e9 | the `wasm_simd` run stopped at the 32-bit hit (18 s, before the benchmark fix) |
| Samsung Galaxy S24, power saving | 2.23e9 | 2.93e9 | power saving: −13 % scalar, −23 % SIMD |
| iPhone (iOS 18.7, Safari) | 5.12e7 | 8.52e7 | ~30x slower than the other phones, not investigated |

The S24 in normal mode with SIMD is about half the laptop browser (3.8e9 vs 7.9e9).

32-bit hits found in the browser (counter 1150101451, SHA1 `c8577147ed9038976bfa23b9fba717f600000000`, the same as the
native engines; rows in commit `fd9f95d`): laptop Chrome, `wasm_simd8` x 12 workers, 10.3 s; Galaxy S24, `wasm_simd` x 8 workers, 18.1 s.

**Run:** `source ~/emsdk/emsdk_env.sh && make wasm && make wasm_serve`, then open `http://localhost:8000/wasm/` (or
`http://<this PC's IP>:8000/wasm/` on a phone in the same network); `make wasm_test` runs `search_tests` in node.

**Still possible:** the browser as a client of `sha1_server` (browsers cannot open TCP sockets: needs a WebSocket endpoint
or a small bridge); `wasm_simd8` in Firefox (why slower with all cores).

## Testing ARM code on an x86 machine

Correctness only (qemu translates every instruction, so speed numbers mean nothing); speed is measured on a real ARM machine.

```
sudo apt install gcc-aarch64-linux-gnu qemu-user
aarch64-linux-gnu-gcc -march=armv8-a+crypto -Wall -Wextra -Wshadow -Werror -O3 -fopenmp search_tests.c -o search_tests_arm -lm
QEMU_LD_PREFIX=/usr/aarch64-linux-gnu qemu-aarch64 ./search_tests_arm
```

On the Apple M5: `make test`, then `./sha1_search -e ENGINE -B 5 -r 3 FILE` for `armsha`, `armsha_x2`, `armsha_x4`, `armsha_x8`, `neon`
and (with libomp) `omp_armsha` vs `omp`; the best N becomes the inner engine of `omp_armsha` in `aad_engine_shani.h`.

### ARM SHA1 on the Apple M5 (Rafael, 2026-11-26)

- **Build:** Apple clang's `-march=native` means plain armv8 (no `__ARM_FEATURE_SHA2`), so no `armsha*` engine was compiled;
  the makefile now uses `-mcpu=native` on Apple ARM (macOS block only, Linux unchanged); `make test`: 202 checks pass
- **1 core** (median of 3 x 5 s, attempts/min; the Mac was busy, see `m5-busy` in [results](results.md)):

| file | neon | armsha | armsha_x2 | armsha_x4 | armsha_x8 |
|---|---|---|---|---|---|
| PPM | 7.30e8 | 1.59e9 | 1.53e9 | 1.65e9 | **1.77e9** |
| PDF (generic path) | 8.12e8 | **1.59e9** | 1.51e9 | 1.57e9 | 1.39e9 |
| PNG | 7.18e8 | 1.24e9 | 1.39e9 | 1.45e9 | **1.58e9** |
| GZIP (noisy) | 4.35e8 | 8.15e8 | 9.76e8 | 1.04e9 | **1.52e9** |

- **All cores** (second run, median of 3 x 5 s): `omp_armsha` with x4 inside vs x8 inside vs `omp`:

| file | omp | omp_armsha (x4) | omp_armsha (x8) |
|---|---|---|---|
| PPM | 3.03e9 | 7.14e9 | **7.44e9** |
| PDF | 3.28e9 | 6.42e9 | **7.22e9** |
| PNG | 2.59e9 | **5.42e9** | 5.37e9 |
| GZIP | 2.89e9 | 6.27e9 | **6.42e9** |

- **Choice:** `omp_armsha` now uses `armsha_x8`: fastest on 1 core for the fast path (PPM, PNG, GZIP); on all cores x4 and x8
  are within the noise (x4 was slightly ahead in a first, busier run, x8 in the second); x2 was never the best
- ARM SHA1 is ~2-2.5x NEON per core and `omp_armsha` 2.1-2.4x `omp`; absolute numbers are low because the Mac was busy
  (omp 3e9 vs 7.10e9 quiet), a quiet report run is still to do

### Group 2: MPI (André, 2026-11-26..28)

`sha1_mpi.c` (`make sha1_mpi`, needs `mpicc`; not part of `make all`). MPI starts P copies of the program (ranks), on one
or more machines; they have separate memory and cooperate only through messages. Each rank runs any engine of
`aad_engines.h`. The design labels are in the file:

- **MPA** rank 0 loads FILE with the usual front-ends and broadcasts the job (`MPI_Bcast` of the struct, same bytes on
  x86 and ARM) and its settings; only rank 0 reads or writes files.
- **MPB** counters are cut into slots of 2^30 (`-S`); rank r owns slots r, r+P, r+2P, ... (interleaved); inside a slot a
  rank calls its engine in its own batch size, so the slot, not the batch, decides who owns which counters (ranks with
  different engines would otherwise overlap). One function, `next_chunk()`, does this for the search, benchmark and
  test modes, so the test checks exactly the splitting the search uses.
- **MPC/MPD** a hit is sent to rank 0 (`MPI_Send`, a small buffered message), which checks it with a full SHA1 of the
  modified file, saves the first good one and sends STOP to every rank; every rank checks for STOP between engine
  calls with `MPI_Iprobe` (never waits), so nobody waits for a slower rank.
- **MPE** at the end rank 0 gathers attempts and times (`MPI_Gather`) and receives exactly the HIT messages still on
  their way (each rank reports how many it sent).
- **MPF** `-B SECONDS -r REPEATS`: CSV in the format of `sha1_search -B`, one line per rank and a total line (engine
  `mpi`); the total is the sum of the ranks' own rates (a rank with long engine calls runs past SECONDS, so dividing
  everything by the longest time would wrongly lower the total).
- **MPJ** a rank only sees STOP between engine calls, and a full `omp` batch takes ~1 s; in search mode each rank
  sizes its calls to ~0.25 s of work from its own measured speed (at most its engine's batch, so a GPU keeps its big
  batch), so every rank stops within ~0.25 s of a hit; the summary reports the time to the hit.
- **MPK** energy on any number of machines: on each machine the lowest rank on that host reads that machine's CPU
  (RAPL) and GPU (NVML) energy around each run; rank 0 adds the machines; if any machine cannot read a counter, that
  total is NA (never a sum that silently misses a machine).
- **MPG** `-T` (`make mpi_test`): all ranks search one fixed range at 16 bits (slots of 2^16, a count that is not a
  multiple of the slot, engine calls of 5000 + 1000 x rank counters); rank 0 gathers every hit (`MPI_Gatherv`) and
  compares the set with scalar, each hit checked with a full SHA1. Checked by breaking the splitting on purpose:
  skipping slots, ignoring the position inside a slot and advancing it wrongly all fail the test.
- **MPH** a rank running an `omp*` engine on a single core warns: start with `--bind-to none` (Open MPI pins each rank
  to one core by default).
- **MPI** `-E LIST`: rank r runs item r of the list (the last item for the ranks after it). MPI's own way to mix
  programs, the colon syntax (`mpirun -np 1 ./sha1_mpi -e cuda F : -np 1 ./sha1_mpi -e omp F`) and app files, crash
  the `mpirun` of Ubuntu's Open MPI 5.0.10 / PRRTE 3.0.13 (segfault even with a hello-world program; plain
  `mpirun -np N` works), so the choice is made inside the program, which works with any MPI.

How to run:

```
make sha1_mpi                     # (make CUDA=1 sha1_mpi on a machine with an NVIDIA GPU)
make mpi_test                     # 3 ranks, every engine and example file, plus a mixed run (MPI_MIX=cuda,omp)
mpirun -np 4 ./sha1_mpi -e avx2 FILE                                 # 4 single-core ranks
mpirun -np 2 --bind-to none ./sha1_mpi -E cuda,omp FILE              # GPU + all CPU cores in one search
mpirun -np 2 --bind-to none ./sha1_mpi -E cuda,omp -B 5 -r 3 -c results.csv -m LABEL FILE
mpirun -np 2 --host A,B --bind-to none ./sha1_mpi -e omp FILE        # 2 machines (same Open MPI, same path, ssh)
```

On one machine MPI cannot beat `omp` with the same engine (same cores); it pays off when it combines different
hardware (GPU + CPU) or several machines. A run on 2 machines was not done (team decision, 2026-12-01).

Measured on the RTX 4090 server (Dinis, 2026-11-30, `-E cuda,omp -B 60 -r 3`, all 4 formats; table in
[results](results.md)): the omp rank adds 4.2..6.0e10 (1.6..2.5 % of the GPU), but the cuda rank slows by about as much,
so the total is +1.8 % on the PPM and -1.9..-0.1 % on the others vs cuda alone (measured 5-7 days earlier); omp with 26
threads was not better. With the GPU ~50x the whole CPU, MPI on one machine is not worth it here.

Core Ultra 7 + RTX 5060 Laptop GPU (André's laptop, 2026-12-01, `-E cuda,omp_hybrid`, cuda alone measured the same day):
the total is 3.9..4.7 % below cuda alone on all 4 formats; the omp_hybrid rank adds 5..7 %, but the GPU drops from ~65 W
to ~52 W and the cuda rank loses ~11 % (one shared power and cooling budget in a laptop).
