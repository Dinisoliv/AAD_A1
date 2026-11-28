# AAD_A1: Group 2 (GPU line), details

Moved from `PROGRESS.md` on 2026-11-25, text unchanged; the short status is in [PROGRESS.md](../PROGRESS.md).

## Group 2: GPU line

| Task | Type | Status | Who | Notes |
|---|---|---|---|---|
| PNG front-end | mandatory | ✅ `prepare_png` (branch `png-frontend`) | Group 2 | `counter` tEXt chunk before IEND, 12 decimal digits + leading-'0' filler putting the digits at byte 27 of the tail chunk, the latest for 1 chunk, so the CUDA fast kernel precomputes more rounds (PNA), existing chunk reused (PNB); `job_enable_crc()` now precomputes the CRC up to the first nonce byte; J2: CRC linear, so CRC = const ^ one table entry per digit (`crc_digit[]` in the job, built once); J3: `next_nonce` XORs out the old / in the new entry of the changed digits only (usually 2 lookups). PNG speed before → after (Ultra 7 255H, 3 x 5 s): scalar 4.36e8 → 5.76e8, avx2 9.14e8 → 1.38e9, omp 1.03e10 → 1.45e10 attempts/min (PPM without CRC: 6.34e8, 1.58e9, 1.64e10); tests 5c (reproduces the teacher's final PNG byte by byte, tables = byte-by-byte CRC) |
| Extra file type front-end | mandatory | ✅ GZIP, `prepare_gzip` (branch `png-frontend`) | André | `.gz`/`.tgz`: an EMPTY member appended (RFC 1952 allows several), its header comment = 12 decimal digits; `zcat` output unchanged and no CRC to update (CRC of no data = 0); leading-'0' filler putting the digits at byte 32 of the tail chunk, the latest for 1 chunk (GZA); our member reused if already there (GZB); MTIME 0, OS 255, empty deflate `03 00`; only magic bytes checked, tests 5d run `gzip -t` + `zcat`/`cmp` (GZC); note: `gzip -l` reads only the last member, so it shows CRC 0 and size 0 |
| CUDA engine | mandatory | ✅ all 4 formats on fast kernels (RTX 4090: PPM 2.50e12, PDF 2.44e12, PNG 2.21e12, GZIP 2.35e12 attempts/min) | Dinis | `aad_engine_cuda.h`, `aad_search_cuda_kernel.cu`; registered as `cuda` with `make CUDA=1`; same hits as scalar in `search_tests`; details below |
| CUDA tuning | recommended | ✅ `cuda_tune`, `make cuda_blocks`, `make cuda_variants`; v1 → final +40 % on the PPM | Dinis | 512 counters/thread, batch 2^30, 128 threads/block; ncu: integer ALU 96 % busy, 557 instructions per attempt (PPM) |
| MPI | recommended | ✅ `sha1_mpi.c` (branch `mpi`) | André | rank 0 broadcasts the job; interleaved slots of 2^30 counters; hits checked with a full SHA1 and saved by rank 0, STOP to all, no rank ever waits; `-B` benchmark (CSV like `sha1_search -B`), `-T` test mode (`make mpi_test`); `-E` engine per rank, e.g. GPU + CPU; see the MPI section below |
| WebAssembly ± SIMD | recommended / optional | ⬜ | | |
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
hardware (GPU + CPU) or several machines. Still to do: a run on 2 machines.
