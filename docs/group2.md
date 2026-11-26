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
| WebAssembly ± SIMD | recommended / optional | ⬜ | | |
| SHA hardware instructions | optional | ✅ x86 SHA-NI + ARM SHA1, `aad_engine_shani.h` (branch `shani`); ARM speed measured on the Apple M5 (Rafael): `omp_armsha` = all cores x `armsha_x8`, 2.1-2.4x `omp` (NEON) | André | intrinsics (SA); N = 1/2/4 attempts interleaved, lane ranges like the SIMD engines (SB); fast path for 1 tail chunk with every changing byte at offset >= 32: rounds 0-7 once per piece of counters (radix^digits at >= 32; whole range for GZIP, 10^7 for PNG) and the last 4 rounds skipped since hash[4] = midstate[4] + ROTATE(A76,30) (SC); generic path otherwise, e.g. the PDF (digits at 16) and 2-chunk PPMs (SD); compiled only with `__SHA__` (SE); SF: SHA instructions have no VEX form, so mixing them with 256-bit AVX code costs ~100x (3.8 us per attempt, seen when the compiler inlined the loop into main()): `vzeroupper` before the loops + `noinline`, checked with objdump (no ymm after vzeroupper); Core Ultra 7 255H, 1 P-core (3 x 3 s): shani_x2 1.6..2.2e9 vs avx2 2.4..3.1e9 attempts/min; but per E-core shani_x2 4.2e9 vs avx2 2.3e9 (LP E-core 2.3e9 vs 1.0e9), so with all 16 cores omp_shani 3.2..3.5e10 vs omp 2.1..2.5e10 (+40..55 %) on PPM/PNG/GZIP, PDF 2.2e10 vs 2.5e10 (generic path); tests: shani_update = sha1_update (10000 random), every engine across a digit carry (6b), fast path selection (6c); a mutation (no recompute per piece) is caught by 12 checks; SG (2nd commit): the 128-bit reload of words just written by `next_nonce` with 32-bit stores stalled (no store forwarding), now four 32-bit loads: E-core shani_x2 14.1 -> 11.1 ns per attempt (4.2e9 -> 5.5e9 attempts/min), P-core unchanged (P-cores are limited by the SHA unit itself, ~26 ns for 17 groups); a register counter would add at most ~4 % (measured ceiling) so it was not done; SH: `omp_hybrid` picks avx2 on P-cores and shani_x2 on E-cores per OpenMP piece (CPUID leaf 0x1A, only on hybrid CPUs); all 16 cores (3 x 5 s): PPM 4.32e10, PDF 3.60e10, PNG 3.81e10, GZIP 4.67e10 attempts/min = 1.5..1.9x omp (AVX2); SI (3rd commit): ARM SHA1 (crypto extension: `vsha1c/p/m` = 4 rounds with choose/parity/majority, K added to W by us, `vsha1h` = E as a 32-bit value, `vsha1su0/su1` = schedule, natural lane order) shares the whole engine (fast path, lanes, generic path) through per-processor HW_* step macros; engines `armsha`, `armsha_x2`, `armsha_x4`, `armsha_x8` (ARM has 32 vector registers) and `omp_armsha` (x2 until measured); only with `__ARM_FEATURE_SHA2` (Apple M, Pi 5; not Pi 4); correctness checked here with an ARM cross-compiler and qemu (see below) |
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
