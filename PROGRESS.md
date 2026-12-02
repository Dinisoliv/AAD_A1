# AAD_A1: progress log

Goal: change a few bytes near the end of a file so that its SHA1 ends in 32 zero bits (`...00000000`),
then do the same search with many engines (scalar, SIMD, CUDA, ...) and measure attempts/min.
Task list and "done when" criteria: see `WORK_PLAN.md`.

AI use: Rafael's code is written with Claude (AI assistant) in a co-working way: decisions are taken together,
Claude writes and explains, Rafael reviews and tests every step.

Legend: ✅ done · 🔄 in progress · ⏳ next · ⬜ todo

Details are in `docs/` (moved there on 2026-11-25, text unchanged): [common part](docs/common.md) ·
[Group 1](docs/group1.md) · [Group 2](docs/group2.md) · [all results](docs/results.md) · [activity per commit](docs/activity.md).

## Overview

| Part | Done | In progress | Todo | Who |
|---|---|---|---|---|
| Common part | ✅ 6 of 6 tasks | 0 | 0 | Rafael |
| Group 1: CPU SIMD line | 8 of 8 (PDF, PPM, AVX/NEON, AVX2/AVX-512, OpenMP, CPU energy, other framework: Metal, server + clients) | 0 | 0 | Rafael + Guilherme |
| Group 2: GPU line | 8 of 8 (PNG front-end, GZIP extra file type, CUDA engine, CUDA tuning, GPU energy, WebAssembly ± SIMD, SHA hardware instructions, MPI) | 0 | 0 | Dinis + André |
| Unassigned | 1 of 1 (phones, through the WebAssembly page; Raspberry Pi dropped) | 0 | 0 | Dinis |
| Planning | work plan + ideas list | | | Dinis |

## Team activity (one line per person per day; per commit: [docs/activity.md](docs/activity.md))

| Date | Who | What |
|---|---|---|
| 2026-11-13 | Dinis | Repository + `WORK_PLAN.md` |
| 2026-11-14 | Dinis | Ideas section in `WORK_PLAN.md` |
| 2026-11-14 | Rafael | Common part steps 2–5: full-file SHA1, midstate + tail, engine interface + nonce, scalar engine + `sha1_search` |
| 2026-11-15 | Rafael | Step 6: correctness tests (after restoring the deleted project folder) |
| 2026-11-16 | Rafael | Steps 7–8: benchmark harness, makefile (**common part complete**); ThinkPad scalar benchmark with energy |
| 2026-11-16 | Dinis | Tests compare engine hits with scalar in any order |
| 2026-11-18 | Guilherme | SIMD engines (avx, avx2, avx512f, neon), PDF front-end, OpenMP engines + `make scaling` |
| 2026-11-21 | Dinis | Teacher's CUDA test builds with CUDA 13 |
| 2026-11-22 | Dinis | CUDA engine steps 1–5, `cuda_tune`, NVML GPU energy |
| 2026-11-22 | Rafael | NEON tested on the Apple M5; macOS build |
| 2026-11-23 | André | PNG front-end; GZIP as the extra file type |
| 2026-11-23 | Dinis | CUDA fast kernels and experiments, final RTX 4090 benchmark; `png-frontend` merged |
| 2026-11-23 | Rafael | PPM front-end finished; server + clients |
| 2026-11-24 | André | PNG and GZIP digits as late as possible in their chunk |
| 2026-11-24 | Guilherme | Final 32-bit hit files (4 formats); i7-12700H CPU benchmark with energy (OpenMP, CPU energy done) |
| 2026-11-25 | Dinis | RTX 4090: 32-bit hits on all 4 formats with `cuda`; PNG/GZIP benchmark after the late digits |
| 2026-11-25 | André | SHA-NI engines (`shani*`, `omp_shani`); 32-bit word loads (store-forwarding stall); `omp_hybrid` (AVX2 on P-cores, SHA-NI on E-cores) |
| 2026-11-25 | Rafael | Server + clients on the new `main` (PNG CRC tables, macOS + Linux clients, stop within one batch); OpenMP on the Mac; Metal engine; edge-of-range engine test; fast Metal kernel; Metal energy (powermetrics); quiet M5 OpenMP curve |
| 2026-11-25 | Dinis | WebAssembly: `wasm_simd` / `wasm_simd8` engines, browser page with Web Workers, laptop Chrome + Firefox and 3 phones measured, 32-bit hits in the browser |
| 2026-11-26 | André | ARM SHA1 engines (`armsha*`, `omp_armsha`) from the same engine code; tested with an ARM cross-compiler + qemu |
| 2026-11-26 | Rafael | ARM SHA1 measured on the M5 (`-mcpu=native` on Apple ARM): `omp_armsha` uses `armsha_x8`, 2.1-2.4x `omp` |
| 2026-11-27 | Rafael | "Awesome" item: `movie/movie.mkv`, 96 PPM frames (cat from the assignment PDF, with audio), every frame's SHA1 ends in 00000000 (Metal, 8 min) |
| 2026-11-30 | Rafael | Server + clients across 2 real machines: M5 server, André's laptop client (`omp_hybrid`), 32-bit hits on all 4 formats (`net_hits/`) |
| 2026-12-01 | Rafael | M5 full benchmark (`bench_all_mac.sh`, all engines, 4 formats; fanless Mac got hot: sustained speed) |
| 2026-12-02 | Rafael | M5 rerun with the Mac cool: neon 1.98e9, armsha_x8 3.90e9 (1 core), omp 1.2-1.3e10, omp_armsha 2.5-2.7e10 (all cores) |
| 2026-11-28 | André | MPI search program `sha1_mpi` (interleaved slots, hits checked and saved by rank 0, STOP without waiting, benchmark + test mode, `-E` engine per rank) |
| 2026-11-28..30 | Dinis | i7-1355U with energy: 4 formats, power modes, scaling, compilers (gcc/clang, -O2/-O3), SHA-NI per core and on all cores; GPU server: CPU (first AVX-512 numbers, scaling to 28 threads) and MPI cuda + omp on 4 formats |

## Status

**Common part** ✅ ([details](docs/common.md))

| Task | Status | Files |
|---|---|---|
| File I/O core | ✅ | `aad_file_core.h`, `sha1_file.c` |
| Engine interface + `write_nonce` | ✅ (used unchanged by every engine, CUDA included) | `aad_search.h` |
| Scalar engine | ✅ | `aad_engine_scalar.h`, `aad_engines.h`, `aad_formats.h`, `sha1_search.c` |
| Correctness tests | ✅ `search_tests`: every engine compared with scalar automatically | `search_tests.c` |
| Benchmark harness | ✅ `sha1_search -B`, CSV, RAPL (CPU) + NVML (GPU) energy | `aad_bench.h` |
| Build setup | ✅ `make`, `make test`, `make bench`, `make scaling`; Linux and macOS | `makefile` |

**Group 1: CPU SIMD line** ([details](docs/group1.md))

| Task | Type | Status | Who |
|---|---|---|---|
| PDF front-end | mandatory | ✅ | Guilherme |
| PPM front-end | mandatory | ✅ | Rafael |
| SIMD engine AVX / NEON | mandatory | ✅ AVX (i7-12700H) · NEON (Apple M5) | Guilherme |
| SIMD engine AVX2 / AVX-512 | optional | ✅ AVX2 · AVX-512 (i9-10940X: avx512f 1.15x avx2) | Guilherme |
| OpenMP | recommended | ✅ scaling curves: i7-12700H (with energy), Apple M5 | Guilherme, Rafael |
| Server + clients | recommended | ✅ 4 formats, macOS + Linux; across 2 real machines (M5 server, Core Ultra 7 laptop client) | Rafael |
| Other framework | optional | ✅ Metal on the Apple M5 GPU (`make METAL=1`) | Rafael |
| Energy: CPU | recommended | ✅ RAPL (ThinkPad, i7-12700H, i7-1355U) | Rafael, Guilherme, Dinis |

**Group 2: GPU line** ([details](docs/group2.md))

| Task | Type | Status | Who |
|---|---|---|---|
| PNG front-end | mandatory | ✅ | André |
| Extra file type front-end | mandatory | ✅ GZIP | André |
| CUDA engine | mandatory | ✅ all 4 formats (fast kernels) | Dinis |
| CUDA tuning | recommended | ✅ `cuda_tune`, v1 → final +40 % (PPM) | Dinis |
| MPI | recommended | ✅ `sha1_mpi` (branch `mpi`): any engine per rank (`-E cuda,omp`), GPU + CPU in one search (RTX 4090 server: +1.8 % on PPM, ≈ 0 on the others; Core Ultra 7 + RTX 5060 Laptop: -4 %); 2 machines not done (team decision) | André |
| WebAssembly ± SIMD | recommended / optional | ✅ browser page, `scalar` + `wasm_simd` + `wasm_simd8`, laptop (Chrome, Firefox) + 3 phones | Dinis |
| SHA hardware instructions | optional | ✅ x86 SHA-NI (`shani*`, `omp_shani`, `omp_hybrid`) + ARM SHA1 (`armsha*`, `omp_armsha` = all cores x `armsha_x8`; M5: 2.1-2.4x `omp`) | André |
| Energy: GPU | recommended | ✅ NVML; power-limit sweep | Dinis |

## Headline results

PPM (1 tail chunk), median attempts/min; all runs, the other formats and the energy details: [docs/results.md](docs/results.md),
[Group 1](docs/group1.md), [Group 2](docs/group2.md).

| Engine | Machine | Attempts/min | s per 32-bit hit | Attempts/J |
|---|---|---|---|---|
| scalar | i7-12700H | 1.11e9 | 232 | 6.97e5 (CPU) |
| avx2 | i7-12700H | 2.78e9 | 93 | 1.74e6 (CPU) |
| omp (20 threads x avx2) | i7-12700H | 1.62e10 | 16 | 5.94e6 (CPU) |
| neon | Apple M5, 1 core | 1.98e9 | 130 | NA |
| omp (10 threads x neon) | Apple M5 | 1.22e10 | 21 | NA |
| omp_armsha (10 threads x ARM SHA1) | Apple M5 | 2.74e10 | 9.4 | NA |
| metal (fast kernel) | Apple M5 GPU | 1.29e11 | 2.0 | 1.37e8 (GPU) |
| omp_hybrid (16 cores: avx2 on P-cores, SHA-NI on E-cores) | Core Ultra 7 255H | 4.32e10 | 6.0 | NA |
| cuda | RTX 4090 | 2.50e12 | 0.10 | 1.02e8 (GPU) |
| cuda | RTX 5060 Laptop GPU (Core Ultra 7) | 5.10e11 | 0.51 | 1.31e8 (GPU) |
| wasm_simd8 (12 workers, Chrome) | i7-1355U, browser | 7.93e9 | 33 | NA |
| omp (12 threads x avx2), native | i7-1355U | 1.03e10 | 25 | 7.15e6 (CPU) |
| omp_shani (12 threads x SHA-NI) | i7-1355U | 1.23e10 | 21 | 1.69e7 (CPU) |
| omp (28 threads x avx512f) | i9-10940X (GPU server CPU) | 5.13e10 | 5.0 | NA |
| MPI: cuda + omp | RTX 4090 server | 2.55e12 | 0.10 | 1.01e8 (GPU only) |
| wasm_simd (8 workers, Chrome) | Galaxy S24 phone, browser | 3.82e9 | 67 | NA |

## Unassigned

| Task | Status |
|---|---|
| Phones | ✅ in the browser (WebAssembly page): Nothing Phone (1), Galaxy S24 (normal + power saving), iPhone; 32-bit hit on the S24 ([Group 2](docs/group2.md)) |
| Raspberry Pi | not done (team decision, 2026-12-01) |

## Final hit files (deliverable)

The modified files for the submission archive, all made with `./sha1_search -e omp -z 32` from `main` (2026-11-24,
i7-12700H, 20 threads, power mode not recorded):

| File | From | Counter | SHA1 | Checked |
|---|---|---|---|---|
| `examples/deti_4_2_37_original_final.pdf` | `deti_4_2_37_original.pdf` (`-s 5000000000`) | 7403127615 | `9638c226c330706a88e5354f6e5c90eb00000000` | only change vs original: line `%007403127615` before `startxref` (14 bytes, same as the teacher's template); `startxref` still points at `xref`; `pdfinfo` ok |
| `examples/example_frame_001_original_final.png` | `example_frame_001_original.png` | 10817045105 | `6abe4da4fab4b2f0562583793bba243b00000000` | all bytes before `IEND` unchanged; one `counter` tEXt chunk before `IEND`; every chunk CRC good (`parse_png`); 0 pixels differ |
| `examples/example_frame_001_final.ppm` | `example_frame_001.ppm` | 1150101451 | `c8577147ed9038976bfa23b9fba717f600000000` | header and size unchanged; 20 bytes in the last 14 pixels changed, bit 0 only; opens in ImageMagick |
| `examples/example_frame_001_final.ppm.gz` | `example_frame_001.ppm.gz` | 11648341971 | `b7ae6f2a147d456d68a0bd350531f0f300000000` | original bytes untouched, empty member appended (82 bytes); `gzip -t` ok; `zcat` output identical |

- The PDF search starts at counter 5000000000: from 0 it finds the teacher's counter 4051364713 first, i.e. the teacher's
  `deti_4_2_37_final.pdf` byte by byte (good as a correctness check, but not our own file).
- The earlier `example_frame_001_final.ppm` was a 24-bit test (`...9d000000`), not valid for the submission; replaced.

## Decisions (2026-12-01)

- Not done: MPI on 2 machines, Raspberry Pi.
- CUDA: every run was made on one machine under the same conditions, so no repeated runs.
- Browser (WebAssembly): PPM only.
- Optional, for the future: CPU energy on the GPU server (its RAPL reading is not valid); a quiet Apple M5 CPU run (Rafael: done 2026-12-02, `m5-cool` in [results](docs/results.md)).

## Ideas (from `WORK_PLAN.md`, not committed)

Self-referential files, harder searches (36+ bits, vanity endings), live dashboard, media (WAV; the movie is done: [`movie/`](movie/README.md)).
Done from this list: compiler comparison (gcc vs clang, -O2 vs -O3: clang -O3 +8 % over gcc -O3, [results](docs/results.md)).

## How to build

```bash
make                  # sha1_search, search_tests, sha1_file, sha1_server, sha1_client
make test             # correctness tests: every engine compared with scalar
make CUDA=1 ...       # + cuda engine (NVIDIA GPU);  make METAL=1 ... (macOS): + metal engine  (make clean after switching)
./sha1_search -e omp examples/example_frame_001.ppm      # a real 32-bit search (unknown -e name: lists the engines)
make bench LABEL=x ENGINE=avx2                            # 3 x 60 s benchmark -> results.csv
./bench_all.sh -n LABEL && ./bench_all.sh LABEL            # every engine of this machine x 4 formats (3 x 60 s) -> results.csv; resumable
make sha1_mpi && mpirun -np 2 --bind-to none ./sha1_mpi -E cuda,omp_hybrid FILE   # MPI, one engine per rank
./sha1_server FILE   +   ./sha1_client -e ENGINE HOST    # server + clients
source ~/emsdk/emsdk_env.sh && make wasm && make wasm_serve   # WebAssembly page: http://localhost:8000/wasm/
make wasm_test        # search_tests as WebAssembly, in node
```
