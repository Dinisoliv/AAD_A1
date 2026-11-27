# AAD_A1: Group 2 (GPU line), details

Moved from `PROGRESS.md` on 2026-11-25, text unchanged; the short status is in [PROGRESS.md](../PROGRESS.md).

## Group 2: GPU line

| Task | Type | Status | Who | Notes |
|---|---|---|---|---|
| PNG front-end | mandatory | ✅ `prepare_png` (branch `png-frontend`) | Group 2 | `counter` tEXt chunk before IEND, 12 decimal digits + leading-'0' filler putting the digits at byte 27 of the tail chunk, the latest for 1 chunk, so the CUDA fast kernel precomputes more rounds (PNA), existing chunk reused (PNB); `job_enable_crc()` now precomputes the CRC up to the first nonce byte; J2: CRC linear, so CRC = const ^ one table entry per digit (`crc_digit[]` in the job, built once); J3: `next_nonce` XORs out the old / in the new entry of the changed digits only (usually 2 lookups). PNG speed before → after (Ultra 7 255H, 3 x 5 s): scalar 4.36e8 → 5.76e8, avx2 9.14e8 → 1.38e9, omp 1.03e10 → 1.45e10 attempts/min (PPM without CRC: 6.34e8, 1.58e9, 1.64e10); tests 5c (reproduces the teacher's final PNG byte by byte, tables = byte-by-byte CRC) |
| Extra file type front-end | mandatory | ✅ GZIP, `prepare_gzip` (branch `png-frontend`) | André | `.gz`/`.tgz`: an EMPTY member appended (RFC 1952 allows several), its header comment = 12 decimal digits; `zcat` output unchanged and no CRC to update (CRC of no data = 0); leading-'0' filler putting the digits at byte 32 of the tail chunk, the latest for 1 chunk (GZA); our member reused if already there (GZB); MTIME 0, OS 255, empty deflate `03 00`; only magic bytes checked, tests 5d run `gzip -t` + `zcat`/`cmp` (GZC); note: `gzip -l` reads only the last member, so it shows CRC 0 and size 0 |
| CUDA engine | mandatory | ✅ all 4 formats on fast kernels (RTX 4090: PPM 2.50e12, PDF 2.44e12, PNG 2.21e12, GZIP 2.35e12 attempts/min) | Dinis | `aad_engine_cuda.h`, `aad_search_cuda_kernel.cu`; registered as `cuda` with `make CUDA=1`; same hits as scalar in `search_tests`; details below |
| CUDA tuning | recommended | ✅ `cuda_tune`, `make cuda_blocks`, `make cuda_variants`; v1 → final +40 % on the PPM | Dinis | 512 counters/thread, batch 2^30, 128 threads/block; ncu: integer ALU 96 % busy, 557 instructions per attempt (PPM) |
| MPI | recommended | ⬜ | | |
| WebAssembly ± SIMD | recommended / optional | ✅ `scalar`, `wasm_simd` (4 lanes), `wasm_simd8` (8 lanes) in a browser page with one Web Worker per core | Dinis | `wasm/`, `aad_engine_wasm.h`, `make wasm` / `wasm_serve` / `wasm_test`; laptop Chrome 7.93e9, Firefox 7.85e9 attempts/min (68 % of native `omp`); 3 phones; 32-bit hit in the browser; details below |
| SHA hardware instructions | optional | ⬜ | | |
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

**Results (RTX 4090, 450 W limit, 3 x 60 s median, `results.csv`, `final_bench.txt`, `final_quick.txt`):**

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

Power limit (`nvidia-smi -pl`, `power.csv`, v4 kernel): 450 W 100 % speed / 100 % attempts/J, 350 W 95 % / 115 %,
300 W 91 % / 128 %, 250 W 85 % / 143 %, 200 W 69 % / 147 %.

**Evidence (final kernels; `ncu_final_*.txt`, `sass_counts_final.txt`, `resources_final.txt`, `dmon*.log`):**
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
