# AAD_A1: team activity (one row per commit)

Moved from `PROGRESS.md` on 2026-11-25, text unchanged; the short status is in [PROGRESS.md](../PROGRESS.md).

## Team activity

| Date | Who | What | Commit |
|---|---|---|---|
| 2026-11-13 | Dinis | Repository + `WORK_PLAN.md` | (initial) |
| 2026-11-14 | Dinis | Ideas section added to `WORK_PLAN.md` | `Add ideas section to work plan` |
| 2026-11-14 | Rafael | Common part step 2: full-file SHA1 | `Add file I/O core with full-file SHA1 matching sha1sum` |
| 2026-11-14 | Rafael | Common part step 3: midstate + tail | `Add midstate and tail template (search_job_t) with test` |
| 2026-11-14 | Rafael | Progress log organised by part | `Organise progress log by common part, group 1 and group 2` |
| 2026-11-14 | Rafael | Common part step 4: engine interface + nonce | `Add engine interface with nonce writer, odometer and PNG CRC` |
| 2026-11-14 | Rafael | Common part step 5: scalar engine + search program | `Add scalar engine, PPM front-end and sha1_search program` |
| 2026-11-15 | Rafael | Project folder deleted by mistake; restored from GitHub + local copies of step 5 | (no commit) |
| 2026-11-15 | Rafael | Common part step 6: correctness tests | `Add search_tests: one test program for SHA1, midstate, nonce and all engines` |
| 2026-11-16 | Rafael | Common part step 7: benchmark harness | `Add benchmark mode with median attempts/min, CSV output and RAPL energy` |
| 2026-11-16 | Rafael | First report benchmark: scalar on the ThinkPad, with energy | `Add ThinkPad scalar benchmark results` |
| 2026-11-16 | Rafael | Common part step 8: makefile targets — **common part complete** | `Add makefile targets for search programs, tests and benchmark` |
| 2026-11-18 | Guilherme | Group 1: SIMD engines avx + avx2 (+ avx512f, neon generated, not yet run) | `Add SIMD engine (avx, avx2, avx512f, neon) generated from one macro` |
| 2026-11-18 | Guilherme | Group 1: PDF front-end; real 32-bit hit on the teacher's PDF | `Add PDF front-end: nonce comment before startxref` |
| 2026-11-16 | Dinis | Correctness tests: engine hits compared with scalar in any order (SIMD lanes / GPU threads) | `Compare engine hits with scalar in any order in search_tests` |
| 2026-11-18 | Guilherme | Group 1: OpenMP engines (omp = threads x avx2, omp_scalar) + `make scaling` | `Add OpenMP engines and thread scaling target` |
| 2026-11-21 | Dinis | Group 2: teacher's CUDA test builds with CUDA 13; `CUDA_ARCH` settable per machine | `Build teacher's CUDA test with CUDA 13` (branch `cuda-engine`) |
| 2026-11-22 | Dinis | Group 2: CUDA engine steps 1, 2 (+ fix), wrapper `search_cuda` + `make CUDA=1` | 4 commits, branch `cuda-engine` |
| 2026-11-22 | Dinis | Group 2: `cuda_tune` sweep, NVML GPU energy in the benchmark, RTX 4090 defaults, fast 1-chunk kernel (step 5) | 3 commits, branch `cuda-engine` |
| 2026-11-22 | Rafael | Status check: NEON engine run and tested on an Apple M5; `make` fails on macOS (`-fopenmp`) | (no commit) |
| 2026-11-22 | Rafael | macOS build in the makefile (Homebrew libomp if installed, else no OpenMP); Linux unchanged | `Add macOS build to makefile and update progress log` |
| 2026-11-23 | André | Group 2: PNG front-end (`counter` tEXt chunk before IEND, CRC per attempt, 1 tail chunk); CRC prefix up to the nonce precomputed; per-digit CRC tables + incremental CRC in `next_nonce` (+32..51 %); real 32-bit hit | `Add PNG front-end: counter tEXt chunk before IEND` (branch `png-frontend`) |
| 2026-11-23 | André | Group 2: extra file type = GZIP (empty extra member, nonce in its header comment, no CRC, 1 tail chunk); real 32-bit hit | `Add GZIP front-end: empty extra member with the nonce in its comment` (branch `png-frontend`) |
| 2026-11-23 | Rafael | Group 1: PPM front-end finished (teacher's header rule, output checked with `aad_ppm.h`, 32-bit neon hit) | `Finish PPM front-end: teacher's header rule and output read by aad_ppm.h` |
| 2026-11-23 | Dinis | Group 2: RTX 4090 runs (versions v1..v4, power-limit sweep, dmon, ncu, SASS); fast kernel C: changing digits as a 128-bit register counter (+21 %) | `CUDA fast kernel (C): ...`, results commits (branch `cuda-engine`) |
| 2026-11-23 | Dinis | Group 2: experiments B, D, E, J (`make cuda_variants`); B + D kept (+1.7 %, attempts/J +2.3 %), E and J dropped | `CUDA: B and D on by default ...` |
| 2026-11-23 | Dinis | Group 2: one NK per warp (PDF was 31 % slower than generic, now +35 %); merged `png-frontend`; PNG fast kernel with the CRC in a register; any NVIDIA GPU (arch detected, fatbin + PTX); hits never lost, returned in order | `CUDA fast kernel: one NK per warp ...`, `CUDA: fast kernel for PNG (CRC), any NVIDIA GPU ...` |
| 2026-11-23 | Dinis | Group 2: final RTX 4090 benchmark of all 4 formats + evidence of the final kernels; `main` merged into `cuda-engine` | `RTX 4090 final: ...`, `RTX 4090 evidence for the final kernels: ...` |
| 2026-11-23 | Rafael | Group 1: server + clients (`sha1_server`, `sha1_client`, `aad_net.h`); 32-bit hit with 2 clients on the M5 | `Add server + clients: ranges over TCP, job as text, lost ranges searched again` |
| 2026-11-24 | André | Group 2 (Dinis's suggestion): PNG and GZIP digits at the LATEST position that fits 1 tail chunk (byte 27 / 32 instead of 0), so the CUDA fast kernels precompute ~8 more SHA1 rounds; RTX 5060 Laptop: PNG +4..5 %, GZIP +6 % | `Put PNG and GZIP digits as late as possible in their chunk` (branch `late-digits`) |
| 2026-11-24 | Guilherme | Final 32-bit hit files for all 4 formats in `examples/` (omp, i7-12700H), checked against the assignment PDF; PDF hit is our own (no longer the teacher's); 24-bit test PPM replaced | `Add 32-bit hits for PDF, PNG, PPM and GZIP (omp engine)` |
| 2026-11-24 | Guilherme | Group 1: CPU benchmark with RAPL energy, 5 engines x 4 formats + OpenMP scaling (i7-12700H, throughput-performance); OpenMP and CPU energy done | `Add i7-12700H CPU benchmark with energy` |
| 2026-11-25 | Rafael | Server + clients rebased onto `main` (CUDA, PNG/GZIP front-ends); clients rebuild the per-digit CRC tables; server CSV in the 16-column format; 32-bit PNG hit with 2 clients; CPU name on macOS | `Server + clients: rebuild CRC tables on clients, 16-column CSV, CPU name on macOS` |
| 2026-11-25 | Rafael | `search_tests`: GZIP check uses `gzip -dc` instead of `zcat` (macOS `zcat FILE` looks for `FILE.Z`) | `search_tests: check GZIP output with gzip -dc instead of zcat` |
| 2026-11-25 | Rafael | Server + clients across 2 operating systems: Mac server + Mac client + Linux client (container, gcc 14), 32-bit PNG hit; Linux build of `main` checked (89 checks) | `PROGRESS.md: server + clients across macOS and Linux, Linux build checked` |
| 2026-11-25 | Rafael | Server + clients: a client stops within one engine batch after STOP (SVI, SVJ), not at the end of its range | `sha1_client: stop within one engine batch after STOP` |
| 2026-11-25 | Rafael | Group 1: OpenMP on the Mac (Homebrew libomp): build path tested (89 checks), 32-bit `omp` hits, scaling curve 1..10 threads on the M5 | `Add Metal engine for the Apple GPU (make METAL=1), OpenMP on the Mac, M5 results` |
| 2026-11-25 | Rafael | Group 1, other framework: Metal engine on the Apple M5 GPU (`make METAL=1`): 99 checks, 32-bit hits on all 4 formats, tuning sweep, 3 x 10 s benchmark | `Add Metal engine for the Apple GPU (make METAL=1), OpenMP on the Mac, M5 results` |
| 2026-11-25 | André | Group 2: SHA-NI engines `shani`, `shani_x2`, `shani_x4` (1/2/4 attempts in flight) + `omp_shani`; rounds 0-7 precomputed per piece, rounds 76-79 skipped; fixed a ~100x AVX/SSE mixing slowdown (vzeroupper + noinline); all cores: +40..55 % vs omp (AVX2) on PPM/PNG/GZIP | `Add SHA-NI engines (shani, shani_x2, shani_x4, omp_shani)` (branch `shani`) |
| 2026-11-25 | André | Group 2: SHA-NI message words read with 32-bit loads (store-forwarding stall after `next_nonce`, E-core +28 %, PDF +60 %); `omp_hybrid` = AVX2 on P-cores + SHA-NI on E-cores (CPUID 0x1A); all cores now 3.6..4.7e10, 1.5..1.9x omp | `SHA-NI: 32-bit word loads and omp_hybrid engine` (branch `shani`) |
| 2026-11-25 | Dinis | Group 2, WebAssembly steps 1–2: 64-bit `u64_t` in wasm32 (guard in `aad_data_types.h`), `wasm_simd` / `wasm_simd8` engines with the common SIMD code, `search_tests` silences stderr portably | `WebAssembly step 1-2: ...` |
| 2026-11-25 | Dinis | Group 2, WebAssembly step 3: browser page with one Web Worker per core, `make wasm` / `wasm_serve` / `wasm_test` | `WebAssembly step 3: browser page with Web Workers, ...` |
| 2026-11-25 | Dinis | Group 2, WebAssembly page: CSV also in a text box (no clipboard on `http://<PC IP>`), benchmark mode no longer stops at a hit | `WebAssembly page: CSV also shown in a text box ...`, `WebAssembly page: benchmark mode no longer stops at the first hit` |
| 2026-11-25 | Dinis | Group 2, WebAssembly results: laptop Chrome and Firefox, native comparison, 3 phones, 32-bit hits in the browser | `WebAssembly results: ...` (4 commits) |
| 2026-11-26 | André | Group 2: ARM SHA1 engines `armsha`, `armsha_x2`, `armsha_x4`, `armsha_x8`, `omp_armsha` from the same engine code as SHA-NI (per-processor step macros); tested on this x86 laptop with an ARM cross-compiler + qemu (correctness only); speed to be measured on the Apple M5 | `Add ARM SHA1 engines (armsha*) sharing the SHA-NI engine code` (branch `shani`) |
| 2026-11-26 | Rafael | Group 2 (André's request): ARM SHA1 engines measured on the Apple M5; makefile: `-mcpu=native` on Apple ARM (`-march=native` had no crypto extension, so no `armsha*` engines); `omp_armsha` inner engine x2 -> `armsha_x8`; 1 core armsha ~2-2.5x neon, all cores omp_armsha 2.1-2.4x omp (Mac busy, numbers low) | `omp_armsha: armsha_x8 inside, measured on the Apple M5` (branch `shani`) |
| 2026-11-27 | Dinis | Group 2, WebAssembly: clean Chrome scaling (2, 4, 8, 12 workers); `main` merged into `wasm` (87 WASM / 124 native checks); write-up in `docs/group2.md` | `WebAssembly results: laptop Chrome, clean wasm_simd8 scaling ...`, `Merge main into wasm ...`, `Docs: WebAssembly ...` |
| 2026-11-28 | André | Group 2: MPI search program `sha1_mpi` (MPA..MPI): job broadcast, interleaved slots, hits checked and saved by rank 0, STOP with `MPI_Iprobe`, benchmark (`-B`) and test mode (`-T`, `make mpi_test`), `-E` engine per rank (Ubuntu's `mpirun` crashes on the colon syntax); 21 test checks, 3 deliberate splitting bugs caught; 32-bit hits with 4 x avx2 and with cuda + omp | `Add MPI search program (sha1_mpi)` (branch `mpi`) |
| 2026-11-28..29 | Dinis | i7-1355U benchmarks with RAPL energy: scalar/avx2/omp on 4 formats, power modes (AC/battery, Balanced/Performance/Power Saver), OpenMP scaling 1..12 threads | `i7-1355U: ...` |
| 2026-11-30 | Dinis | i9-10940X (GPU server CPU): scalar, avx2, avx512f (first AVX-512 numbers), omp scaling 1..28 threads, omp on 4 formats; MPI `-E cuda,omp` on 4 formats + omp 26 threads | `i9-10940X ...`, `RTX 4090 server: MPI GPU + CPU ...` |
| 2026-11-30 | Dinis | i7-1355U: compiler comparison (gcc 13 / clang 18, -O2 / -O3, avx2 on 1 P-core); SHA-NI on 1 P-core / 1 E-core and on all cores (`omp_shani`, `omp_hybrid`) on 4 formats; docs updated with all of these | `i7-1355U: compiler comparison ...`, `i7-1355U: SHA-NI ...` |
