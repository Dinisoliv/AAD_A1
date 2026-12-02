# AAD_A1: all results (search runs and benchmarks)

Moved from `PROGRESS.md` on 2026-11-25, text unchanged; the short status is in [PROGRESS.md](../PROGRESS.md).

## Results

Search runs:

| Date | Machine | Engine | File | Bits | Attempts | Time | Attempts/min | Result |
|---|---|---|---|---|---|---|---|---|
| 2026-11-14 | Intel Xeon @ 2.10 GHz (cloud VM, 1 core) | scalar | `example_frame_001.ppm` (1 tail chunk) | 32 | 1,150,101,452 | 96.3 s | 7.2e8 | hit, counter 1150101451, SHA1 `c8577147ed9038976bfa23b9fba717f600000000` |

| 2026-11-18 | Intel Core i7-12700H | avx2 | `deti_4_2_37_original.pdf` (1 tail chunk) | 32 | 4,051,364,714 | 78.0 s | 3.1e9 | hit, counter 4051364713, SHA1 `f04350e83b1f1bb340ae2c81f7b9b10e00000000` (= teacher's) |
| 2026-11-23 | Intel Core Ultra 7 255H (16 cores) | omp | `example_frame_001_original.png` (1 tail chunk) | 32 | 1,765,412,154 | 7.5 s | 1.4e10 | hit, counter 1765412153, SHA1 `35f65903b7584b874f61bc3adcf6d75b00000000`, all chunk CRCs good, pixels unchanged |
| 2026-11-23 | Intel Core Ultra 7 255H (16 cores) | omp | `example_frame_001.ppm.gz` (1 tail chunk) | 32 | 3,103,507,261 | 10.7 s | 1.7e10 | hit, counter 3103507260, SHA1 `dae5a7f6d1cece9135ab498a4d7175f800000000`, `gzip -t` ok, `zcat` = the original PPM |
| 2026-11-24 | Intel Core i7-12700H (20 threads) | omp | `deti_4_2_37_original.pdf` | 32 | 4,051,364,714 | 14.8 s | 1.6e10 | hit, counter 4051364713 (= teacher's file again) |
| 2026-11-24 | Intel Core i7-12700H (20 threads) | omp | `deti_4_2_37_original.pdf`, `-s 5000000000` | 32 | 2,403,127,616 | 8.2 s | 1.7e10 | hit, counter 7403127615, SHA1 `9638c226c330706a88e5354f6e5c90eb00000000` (final file) |
| 2026-11-24 | Intel Core i7-12700H (20 threads) | omp | `example_frame_001_original.png` | 32 | 10,817,045,106 | 44.5 s | 1.5e10 | hit, counter 10817045105, SHA1 `6abe4da4fab4b2f0562583793bba243b00000000` (final file) |
| 2026-11-24 | Intel Core i7-12700H (20 threads) | omp | `example_frame_001.ppm` | 32 | 1,150,101,452 | 5.2 s | 1.3e10 | hit, counter 1150101451, SHA1 `c8577147ed9038976bfa23b9fba717f600000000` (final file) |
| 2026-11-24 | Intel Core i7-12700H (20 threads) | omp | `example_frame_001.ppm.gz` | 32 | 11,648,341,972 | 45.9 s | 1.5e10 | hit, counter 11648341971, SHA1 `b7ae6f2a147d456d68a0bd350531f0f300000000` (final file) |

| 2026-11-23 | Apple M5 (10 cores) | neon | `example_frame_001.ppm` (1 tail chunk) | 32 | 1,150,101,452 | 79.6 s | 8.7e8 | hit, counter 1150101451, SHA1 `c8577147ed9038976bfa23b9fba717f600000000` (= scalar's) |

| 2026-11-23 | Apple M5, server + 2 clients (neon + scalar) | net | `example_frame_001.ppm` (1 tail chunk) | 32 | 1,153,241,862 | 24.2 s | 2.9e9 | hit, counter 1150101451 (found by the neon client), SHA1 `c8577147ed9038976bfa23b9fba717f600000000` |
| 2026-11-25 | Apple M5, server + 2 clients (neon + scalar) | net | `example_frame_001_original.png` (1 tail chunk) | 32 | 10,634,553,444 | 225.1 s | 2.8e9 | hit, counter 10888326809 (found by the scalar client), SHA1 `ae52cb7a49ac53269340b4a2768b69ef00000000` |
| 2026-11-25 | Apple M5: server + neon client (macOS) + neon client (Linux container) | net | `example_frame_001_original.png` (1 tail chunk) | 32 | 10,782,128,921 | 357.7 s | 1.8e9 | hit, counter 10888326809 (found by the macOS client), SHA1 `ae52cb7a49ac53269340b4a2768b69ef00000000` |
| 2026-11-25 | Apple M5 GPU (10 cores) | metal | `example_frame_001.ppm` (1 tail chunk) | 32 | 1,150,101,452 | 1.2 s | 5.8e10 | hit, counter 1150101451 (= final file) |
| 2026-11-25 | Apple M5 GPU (10 cores) | metal | `deti_4_2_37_original.pdf`, `-s 5000000000` | 32 | 2,403,127,616 | 1.7 s | 8.4e10 | hit, counter 7403127615 (= final file) |
| 2026-11-25 | Apple M5 GPU (10 cores) | metal | `example_frame_001_original.png` | 32 | 10,817,045,106 | 6.3 s | 1.0e11 | hit, counter 10817045105 (= final file) |
| 2026-11-25 | Apple M5 GPU (10 cores) | metal | `example_frame_001.ppm.gz` | 32 | 11,648,341,972 | 6.2 s | 1.1e11 | hit, counter 11648341971 (= final file) |
| 2026-11-25 | Intel Core i7-1355U, Chrome 157 (WebAssembly page, 12 workers) | wasm_simd8 | `example_frame_001.ppm` (1 tail chunk) | 32 | 1,150,101,452 | 10.3 s | 6.7e9 | hit, counter 1150101451, SHA1 `c8577147ed9038976bfa23b9fba717f600000000`, file downloaded from the page |
| 2026-11-25 | Samsung Galaxy S24, Chrome (WebAssembly page, 8 workers) | wasm_simd | `example_frame_001.ppm` (1 tail chunk) | 32 | 1,150,101,452 | 18.1 s | 3.8e9 | hit, counter 1150101451 (same file) |

Reproduce instantly: `./sha1_search -s 1150101451 examples/example_frame_001.ppm`.
Expected time per 32-bit hit at this speed: 2^32 / (7.2e8 / 60) ≈ 6 minutes (this run was lucky).

Benchmarks (`sha1_search -B`, median of the runs):

| Date | Label | Machine | Engine | File (tail chunks) | Runs | Attempts/min | Attempts/s | Energy |
|---|---|---|---|---|---|---|---|---|
| 2026-11-16 | cloud-vm | Intel Xeon @ 2.10 GHz (2 cores) | scalar | `example_frame_001.ppm` (1) | 3 x 5 s | 7.48e8 | 1.25e7 | NA (no RAPL) |
| 2026-11-16 | thinkpad | Intel Core i7-8565U @ 1.80 GHz (8 cores) | scalar | `example_frame_001.ppm` (1) | 3 x 60 s | 6.71e8 | 1.12e7 | 39.2 W, 2.86e5 attempts/J |
| 2026-11-18 | test | Intel Core i7-12700H | scalar | `example_frame_001.ppm` (1) | 3 x 5 s | 1.04e9 | 1.73e7 | NA |
| 2026-11-18 | test | Intel Core i7-12700H | avx | `example_frame_001.ppm` (1) | 3 x 5 s | 1.59e9 | 2.65e7 | NA |
| 2026-11-18 | test | Intel Core i7-12700H | avx2 | `example_frame_001.ppm` (1) | 3 x 5 s | 2.68e9 | 4.46e7 | NA |
| 2026-11-22 | m5 | Apple M5 (10 cores), Apple clang, no OpenMP | scalar | `example_frame_001.ppm` (1) | 3 x 5 s | 4.16e8 | 6.93e6 | NA (no RAPL) |
| 2026-11-22 | m5 | Apple M5 (10 cores), Apple clang, no OpenMP | neon | `example_frame_001.ppm` (1) | 3 x 5 s | 7.37e8 | 1.23e7 | NA (no RAPL) |
| 2026-11-23 | rtx4090-final | i9-10940X + NVIDIA GeForce RTX 4090 | cuda | `example_frame_001.ppm` (1) | 3 x 60 s | 2.50e12 | 4.17e10 | GPU 409 W, 1.02e8 attempts/J |
| 2026-11-23 | rtx4090-final | i9-10940X + NVIDIA GeForce RTX 4090 | cuda | `deti_4_2_37_original.pdf` (1) | 3 x 60 s | 2.44e12 | 4.07e10 | GPU 398 W, 1.02e8 attempts/J |
| 2026-11-23 | rtx4090-final | i9-10940X + NVIDIA GeForce RTX 4090 | cuda | `example_frame_001_original.png` (1) | 3 x 60 s | 2.21e12 | 3.68e10 | GPU 397 W, 9.27e7 attempts/J |
| 2026-11-23 | rtx4090-final | i9-10940X + NVIDIA GeForce RTX 4090 | cuda | `example_frame_001.ppm.gz` (1) | 3 x 60 s | 2.35e12 | 3.92e10 | GPU 395 W, 9.94e7 attempts/J |
| 2026-11-23 | rtx4090-pdf | i9-10940X + NVIDIA GeForce RTX 4090 | cuda | `deti_4_2_37_original.pdf` (1) | 3 x 60 s | 2.48e+12 | 4.13e+10 | GPU 418 W, 9.88e+07 attempts/J |
| 2026-11-25 | rtx4090-late-digits | i9-10940X + NVIDIA GeForce RTX 4090 | cuda | `example_frame_001_original.png` (1) | 3 x 60 s | 2.32e+12 | 3.87e+10 | GPU 418 W, 9.25e+07 attempts/J |
| 2026-11-25 | rtx4090-late-digits | i9-10940X + NVIDIA GeForce RTX 4090 | cuda | `example_frame_001.ppm.gz` (1) | 3 x 60 s | 2.53e+12 | 4.21e+10 | GPU 402 W, 1.05e+08 attempts/J |
| 2026-11-23 | m5 | Apple M5 (10 cores), on battery, Low Power Mode off | scalar | `example_frame_001.ppm` (1) | 3 x 3 s | 1.13e9 | 1.88e7 | NA (no RAPL) |
| 2026-11-23 | m5 | Apple M5 (10 cores), on battery, Low Power Mode off | neon | `example_frame_001.ppm` (1) | 3 x 3 s | 1.93e9 | 3.21e7 | NA (no RAPL) |
| 2026-11-24 | rtx5060-before | Intel Core Ultra 7 255H + NVIDIA GeForce RTX 5060 Laptop GPU | cuda | `example_frame_001_original.png` (1), digits at byte 0 | 2 x (3 x 10 s) | 4.48e11 | 7.46e9 | NA |
| 2026-11-24 | rtx5060-after | Intel Core Ultra 7 255H + NVIDIA GeForce RTX 5060 Laptop GPU | cuda | `example_frame_001_original.png` (1), digits at byte 27 | 2 x (3 x 10 s) | 4.67e11 | 7.78e9 | NA (+4.3 %) |
| 2026-11-24 | rtx5060-before | Intel Core Ultra 7 255H + NVIDIA GeForce RTX 5060 Laptop GPU | cuda | `example_frame_001.ppm.gz` (1), digits at byte 0 | 2 x (3 x 10 s) | 4.71e11 | 7.86e9 | NA |
| 2026-11-24 | rtx5060-after | Intel Core Ultra 7 255H + NVIDIA GeForce RTX 5060 Laptop GPU | cuda | `example_frame_001.ppm.gz` (1), digits at byte 32 | 2 x (3 x 10 s) | 4.99e11 | 8.31e9 | NA (+5.8 %) |
| 2026-12-01 | ultra7-perf-ac-gpu | Intel Core Ultra 7 255H + RTX 5060 Laptop GPU, AC, Performance | cuda | `example_frame_001.ppm` (1) | 3 x 60 s | 5.10e+11 | 8.51e+09 | CPU 14.4 W, 5.90e+08 attempts/J; GPU 65 W, 1.31e+08 attempts/J (GPU: sampled power) |
| 2026-12-01 | ultra7-perf-ac-gpu | Intel Core Ultra 7 255H + RTX 5060 Laptop GPU, AC, Performance | cuda | `deti_4_2_37_original.pdf` (1) | 3 x 60 s | 5.12e+11 | 8.53e+09 | CPU 14.3 W, 5.95e+08 attempts/J; GPU 65 W, 1.31e+08 attempts/J (GPU: sampled power) |
| 2026-12-01 | ultra7-perf-ac-gpu | Intel Core Ultra 7 255H + RTX 5060 Laptop GPU, AC, Performance | cuda | `example_frame_001_original.png` (1) | 3 x 60 s | 4.78e+11 | 7.97e+09 | CPU 14.4 W, 5.56e+08 attempts/J; GPU 65 W, 1.23e+08 attempts/J (GPU: sampled power) |
| 2026-12-01 | ultra7-perf-ac-gpu | Intel Core Ultra 7 255H + RTX 5060 Laptop GPU, AC, Performance | cuda | `example_frame_001.ppm.gz` (1) | 3 x 60 s | 5.13e+11 | 8.56e+09 | CPU 14.3 W, 5.98e+08 attempts/J; GPU 65 W, 1.32e+08 attempts/J (GPU: sampled power) |
| 2026-12-01 | ultra7-perf-ac-mpi-rank0 | Ultra 7 255H + RTX 5060 Laptop, MPI 2 ranks (cuda + omp_hybrid), rank only | cuda | `example_frame_001.ppm` (1) | 3 x 60 s | 4.54e+11 | 7.57e+09 | NA |
| 2026-12-01 | ultra7-perf-ac-mpi-rank1 | Ultra 7 255H + RTX 5060 Laptop, MPI 2 ranks (cuda + omp_hybrid), rank only | omp_hybrid | `example_frame_001.ppm` (1) | 3 x 60 s | 3.29e+10 | 5.49e+08 | NA |
| 2026-12-01 | ultra7-perf-ac-mpi | Ultra 7 255H + RTX 5060 Laptop, MPI 2 ranks (cuda + omp_hybrid), total | mpi | `example_frame_001.ppm` (1) | 3 x 60 s | 4.88e+11 | 8.13e+09 | CPU 27.9 W, 2.89e+08 attempts/J; GPU 52 W, 1.56e+08 attempts/J (GPU: sampled power) |
| 2026-12-01 | ultra7-perf-ac-mpi-rank0 | Ultra 7 255H + RTX 5060 Laptop, MPI 2 ranks (cuda + omp_hybrid), rank only | cuda | `deti_4_2_37_original.pdf` (1) | 3 x 60 s | 4.65e+11 | 7.75e+09 | NA |
| 2026-12-01 | ultra7-perf-ac-mpi-rank1 | Ultra 7 255H + RTX 5060 Laptop, MPI 2 ranks (cuda + omp_hybrid), rank only | omp_hybrid | `deti_4_2_37_original.pdf` (1) | 3 x 60 s | 2.71e+10 | 4.52e+08 | NA |
| 2026-12-01 | ultra7-perf-ac-mpi | Ultra 7 255H + RTX 5060 Laptop, MPI 2 ranks (cuda + omp_hybrid), total | mpi | `deti_4_2_37_original.pdf` (1) | 3 x 60 s | 4.92e+11 | 8.2e+09 | CPU 25.3 W, 3.24e+08 attempts/J; GPU 54 W, 1.51e+08 attempts/J (GPU: sampled power) |
| 2026-12-01 | ultra7-perf-ac-mpi-rank0 | Ultra 7 255H + RTX 5060 Laptop, MPI 2 ranks (cuda + omp_hybrid), rank only | cuda | `example_frame_001_original.png` (1) | 3 x 60 s | 4.31e+11 | 7.18e+09 | NA |
| 2026-12-01 | ultra7-perf-ac-mpi-rank1 | Ultra 7 255H + RTX 5060 Laptop, MPI 2 ranks (cuda + omp_hybrid), rank only | omp_hybrid | `example_frame_001_original.png` (1) | 3 x 60 s | 2.60e+10 | 4.34e+08 | NA |
| 2026-12-01 | ultra7-perf-ac-mpi | Ultra 7 255H + RTX 5060 Laptop, MPI 2 ranks (cuda + omp_hybrid), total | mpi | `example_frame_001_original.png` (1) | 3 x 60 s | 4.57e+11 | 7.61e+09 | CPU 25.6 W, 2.98e+08 attempts/J; GPU 54 W, 1.41e+08 attempts/J (GPU: sampled power) |
| 2026-12-01 | ultra7-perf-ac-mpi-rank0 | Ultra 7 255H + RTX 5060 Laptop, MPI 2 ranks (cuda + omp_hybrid), rank only | cuda | `example_frame_001.ppm.gz` (1) | 3 x 60 s | 4.54e+11 | 7.57e+09 | NA |
| 2026-12-01 | ultra7-perf-ac-mpi-rank1 | Ultra 7 255H + RTX 5060 Laptop, MPI 2 ranks (cuda + omp_hybrid), rank only | omp_hybrid | `example_frame_001.ppm.gz` (1) | 3 x 60 s | 3.51e+10 | 5.85e+08 | NA |
| 2026-12-01 | ultra7-perf-ac-mpi | Ultra 7 255H + RTX 5060 Laptop, MPI 2 ranks (cuda + omp_hybrid), total | mpi | `example_frame_001.ppm.gz` (1) | 3 x 60 s | 4.89e+11 | 8.16e+09 | CPU 28.0 W, 2.91e+08 attempts/J; GPU 52 W, 1.58e+08 attempts/J (GPU: sampled power) |
| 2026-11-25 | m5-metal | Apple M5 GPU (10 cores), on AC power | metal | `example_frame_001.ppm` (1) | 3 x 10 s | 9.19e10 | 1.53e+09 | NA (no RAPL / NVML) |
| 2026-11-25 | m5-metal | Apple M5 GPU (10 cores), on AC power | metal | `deti_4_2_37_original.pdf` (1) | 3 x 10 s | 8.92e10 | 1.49e+09 | NA (no RAPL / NVML) |
| 2026-11-25 | m5-metal | Apple M5 GPU (10 cores), on AC power | metal | `example_frame_001_original.png` (1) | 3 x 10 s | 8.46e10 | 1.41e+09 | NA (no RAPL / NVML) |
| 2026-11-25 | m5-metal | Apple M5 GPU (10 cores), on AC power | metal | `example_frame_001.ppm.gz` (1) | 3 x 10 s | 8.88e10 | 1.48e+09 | NA (no RAPL / NVML) |
| 2026-11-25 | ultra7-1-P-core | Intel Core Ultra 7 255H (6P+8E+2LP), 1 P-core | avx2 | `example_frame_001.ppm.gz` (1) | 3 x 3 s | 2.99e9 | 4.98e+07 | NA |
| 2026-11-25 | ultra7-1-P-core | Intel Core Ultra 7 255H (6P+8E+2LP), 1 P-core | shani | `example_frame_001.ppm.gz` (1) | 3 x 3 s | 1.84e9 | 3.07e+07 | NA |
| 2026-11-25 | ultra7-1-P-core | Intel Core Ultra 7 255H (6P+8E+2LP), 1 P-core | shani_x2 | `example_frame_001.ppm.gz` (1) | 3 x 3 s | 2.22e9 | 3.7e+07 | NA |
| 2026-11-25 | ultra7-1-P-core | Intel Core Ultra 7 255H (6P+8E+2LP), 1 P-core | shani_x4 | `example_frame_001.ppm.gz` (1) | 3 x 3 s | 2.23e9 | 3.72e+07 | NA |
| 2026-11-25 | ultra7-1-E-core | Intel Core Ultra 7 255H (6P+8E+2LP), 1 E-core | avx2 | `example_frame_001.ppm.gz` (1) | 3 x 3 s | 2.33e9 | 3.88e+07 | NA |
| 2026-11-25 | ultra7-1-E-core | Intel Core Ultra 7 255H (6P+8E+2LP), 1 E-core | shani_x2 | `example_frame_001.ppm.gz` (1) | 3 x 3 s | 4.20e9 | 7e+07 | NA |
| 2026-11-25 | ultra7-16-cores | Intel Core Ultra 7 255H (6P+8E+2LP), 16 cores | omp | `example_frame_001.ppm` (1) | 3 x 3 s | 2.29e10 | 3.82e+08 | NA |
| 2026-11-25 | ultra7-16-cores | Intel Core Ultra 7 255H (6P+8E+2LP), 16 cores | omp_shani | `example_frame_001.ppm` (1) | 3 x 3 s | 3.41e10 | 5.68e+08 | NA |
| 2026-11-25 | ultra7-16-cores | Intel Core Ultra 7 255H (6P+8E+2LP), 16 cores | omp | `deti_4_2_37_original.pdf` (1) | 3 x 3 s | 2.47e10 | 4.12e+08 | NA |
| 2026-11-25 | ultra7-16-cores | Intel Core Ultra 7 255H (6P+8E+2LP), 16 cores | omp_shani | `deti_4_2_37_original.pdf` (1) | 3 x 3 s | 2.22e10 | 3.7e+08 | NA |
| 2026-11-25 | ultra7-16-cores | Intel Core Ultra 7 255H (6P+8E+2LP), 16 cores | omp | `example_frame_001_original.png` (1) | 3 x 3 s | 2.07e10 | 3.45e+08 | NA |
| 2026-11-25 | ultra7-16-cores | Intel Core Ultra 7 255H (6P+8E+2LP), 16 cores | omp_shani | `example_frame_001_original.png` (1) | 3 x 3 s | 3.21e10 | 5.35e+08 | NA |
| 2026-11-25 | ultra7-16-cores | Intel Core Ultra 7 255H (6P+8E+2LP), 16 cores | omp | `example_frame_001.ppm.gz` (1) | 3 x 3 s | 2.45e10 | 4.08e+08 | NA |
| 2026-11-25 | ultra7-16-cores | Intel Core Ultra 7 255H (6P+8E+2LP), 16 cores | omp_shani | `example_frame_001.ppm.gz` (1) | 3 x 3 s | 3.48e10 | 5.8e+08 | NA |
| 2026-11-25 | ultra7-1-P-core | Intel Core Ultra 7 255H (6P+8E+2LP), 1 P-core | shani_x2 (SG) | `example_frame_001.ppm.gz` (1) | 3 x 3 s | 2.18e9 | 3.63e+07 | NA |
| 2026-11-25 | ultra7-1-E-core | Intel Core Ultra 7 255H (6P+8E+2LP), 1 E-core | shani_x2 (SG) | `example_frame_001.ppm.gz` (1) | 3 x 3 s | 5.54e9 | 9.23e+07 | NA |
| 2026-11-25 | ultra7-1-E-core | Intel Core Ultra 7 255H (6P+8E+2LP), 1 E-core | shani_x4 (SG) | `example_frame_001.ppm.gz` (1) | 3 x 3 s | 4.83e9 | 8.05e+07 | NA |
| 2026-11-25 | ultra7-16-cores | Intel Core Ultra 7 255H (6P+8E+2LP), 16 cores | omp | `example_frame_001.ppm` (1) | 3 x 5 s | 2.30e10 | 3.83e+08 | NA |
| 2026-11-25 | ultra7-16-cores | Intel Core Ultra 7 255H (6P+8E+2LP), 16 cores | omp_shani (SG) | `example_frame_001.ppm` (1) | 3 x 5 s | 4.17e10 | 6.95e+08 | NA |
| 2026-11-25 | ultra7-16-cores | Intel Core Ultra 7 255H (6P+8E+2LP), 16 cores | omp_hybrid | `example_frame_001.ppm` (1) | 3 x 5 s | 4.32e10 | 7.2e+08 | NA |
| 2026-11-25 | ultra7-16-cores | Intel Core Ultra 7 255H (6P+8E+2LP), 16 cores | omp | `deti_4_2_37_original.pdf` (1) | 3 x 5 s | 2.47e10 | 4.12e+08 | NA |
| 2026-11-25 | ultra7-16-cores | Intel Core Ultra 7 255H (6P+8E+2LP), 16 cores | omp_shani (SG) | `deti_4_2_37_original.pdf` (1) | 3 x 5 s | 3.21e10 | 5.35e+08 | NA |
| 2026-11-25 | ultra7-16-cores | Intel Core Ultra 7 255H (6P+8E+2LP), 16 cores | omp_hybrid | `deti_4_2_37_original.pdf` (1) | 3 x 5 s | 3.60e10 | 6e+08 | NA |
| 2026-11-25 | ultra7-16-cores | Intel Core Ultra 7 255H (6P+8E+2LP), 16 cores | omp | `example_frame_001_original.png` (1) | 3 x 5 s | 2.06e10 | 3.43e+08 | NA |
| 2026-11-25 | ultra7-16-cores | Intel Core Ultra 7 255H (6P+8E+2LP), 16 cores | omp_shani (SG) | `example_frame_001_original.png` (1) | 3 x 5 s | 3.56e10 | 5.93e+08 | NA |
| 2026-11-25 | ultra7-16-cores | Intel Core Ultra 7 255H (6P+8E+2LP), 16 cores | omp_hybrid | `example_frame_001_original.png` (1) | 3 x 5 s | 3.81e10 | 6.35e+08 | NA |
| 2026-11-25 | ultra7-16-cores | Intel Core Ultra 7 255H (6P+8E+2LP), 16 cores | omp | `example_frame_001.ppm.gz` (1) | 3 x 5 s | 2.45e10 | 4.08e+08 | NA |
| 2026-11-25 | ultra7-16-cores | Intel Core Ultra 7 255H (6P+8E+2LP), 16 cores | omp_shani (SG) | `example_frame_001.ppm.gz` (1) | 3 x 5 s | 4.35e10 | 7.25e+08 | NA |
| 2026-11-25 | ultra7-16-cores | Intel Core Ultra 7 255H (6P+8E+2LP), 16 cores | omp_hybrid | `example_frame_001.ppm.gz` (1) | 3 x 5 s | 4.67e10 | 7.78e+08 | NA |
| 2026-11-26 | m5-busy-1core | Apple M5, 1 core, busy | neon | `example_frame_001.ppm` (1) | 3 x 5 s | 7.30e8 | 1.22e+07 | NA |
| 2026-11-26 | m5-busy-1core | Apple M5, 1 core, busy | armsha | `example_frame_001.ppm` (1) | 3 x 5 s | 1.59e9 | 2.66e+07 | NA |
| 2026-11-26 | m5-busy-1core | Apple M5, 1 core, busy | armsha_x2 | `example_frame_001.ppm` (1) | 3 x 5 s | 1.53e9 | 2.54e+07 | NA |
| 2026-11-26 | m5-busy-1core | Apple M5, 1 core, busy | armsha_x4 | `example_frame_001.ppm` (1) | 3 x 5 s | 1.65e9 | 2.75e+07 | NA |
| 2026-11-26 | m5-busy-1core | Apple M5, 1 core, busy | armsha_x8 | `example_frame_001.ppm` (1) | 3 x 5 s | 1.77e9 | 2.95e+07 | NA |
| 2026-11-26 | m5-busy-1core-march-native | Apple M5, 1 core, busy | neon (old -march=native build) | `example_frame_001.ppm` (1) | 3 x 5 s | 7.32e8 | 1.22e+07 | NA |
| 2026-11-26 | m5-busy-1core | Apple M5, 1 core, busy | neon | `deti_4_2_37_original.pdf` (1) | 3 x 5 s | 8.12e8 | 1.35e+07 | NA |
| 2026-11-26 | m5-busy-1core | Apple M5, 1 core, busy | armsha | `deti_4_2_37_original.pdf` (1) | 3 x 5 s | 1.59e9 | 2.65e+07 | NA |
| 2026-11-26 | m5-busy-1core | Apple M5, 1 core, busy | armsha_x2 | `deti_4_2_37_original.pdf` (1) | 3 x 5 s | 1.51e9 | 2.51e+07 | NA |
| 2026-11-26 | m5-busy-1core | Apple M5, 1 core, busy | armsha_x4 | `deti_4_2_37_original.pdf` (1) | 3 x 5 s | 1.57e9 | 2.62e+07 | NA |
| 2026-11-26 | m5-busy-1core | Apple M5, 1 core, busy | armsha_x8 | `deti_4_2_37_original.pdf` (1) | 3 x 5 s | 1.39e9 | 2.32e+07 | NA |
| 2026-11-26 | m5-busy-1core-march-native | Apple M5, 1 core, busy | neon (old -march=native build) | `deti_4_2_37_original.pdf` (1) | 3 x 5 s | 7.75e8 | 1.29e+07 | NA |
| 2026-11-26 | m5-busy-1core | Apple M5, 1 core, busy | neon | `example_frame_001_original.png` (1) | 3 x 5 s | 7.18e8 | 1.2e+07 | NA |
| 2026-11-26 | m5-busy-1core | Apple M5, 1 core, busy | armsha | `example_frame_001_original.png` (1) | 3 x 5 s | 1.24e9 | 2.07e+07 | NA |
| 2026-11-26 | m5-busy-1core | Apple M5, 1 core, busy | armsha_x2 | `example_frame_001_original.png` (1) | 3 x 5 s | 1.39e9 | 2.32e+07 | NA |
| 2026-11-26 | m5-busy-1core | Apple M5, 1 core, busy | armsha_x4 | `example_frame_001_original.png` (1) | 3 x 5 s | 1.45e9 | 2.42e+07 | NA |
| 2026-11-26 | m5-busy-1core | Apple M5, 1 core, busy | armsha_x8 | `example_frame_001_original.png` (1) | 3 x 5 s | 1.58e9 | 2.63e+07 | NA |
| 2026-11-26 | m5-busy-1core-march-native | Apple M5, 1 core, busy | neon (old -march=native build) | `example_frame_001_original.png` (1) | 3 x 5 s | 7.10e8 | 1.18e+07 | NA |
| 2026-11-26 | m5-busy-1core | Apple M5, 1 core, busy | neon | `example_frame_001.ppm.gz` (1) | 3 x 5 s | 4.35e8 | 7.26e+06 | NA |
| 2026-11-26 | m5-busy-1core | Apple M5, 1 core, busy | armsha | `example_frame_001.ppm.gz` (1) | 3 x 5 s | 8.15e8 | 1.36e+07 | NA |
| 2026-11-26 | m5-busy-1core | Apple M5, 1 core, busy | armsha_x2 | `example_frame_001.ppm.gz` (1) | 3 x 5 s | 9.76e8 | 1.63e+07 | NA |
| 2026-11-26 | m5-busy-1core | Apple M5, 1 core, busy | armsha_x4 | `example_frame_001.ppm.gz` (1) | 3 x 5 s | 1.04e9 | 1.73e+07 | NA |
| 2026-11-26 | m5-busy-1core | Apple M5, 1 core, busy | armsha_x8 | `example_frame_001.ppm.gz` (1) | 3 x 5 s | 1.52e9 | 2.53e+07 | NA |
| 2026-11-26 | m5-busy-1core-march-native | Apple M5, 1 core, busy | neon (old -march=native build) | `example_frame_001.ppm.gz` (1) | 3 x 5 s | 5.41e8 | 9.01e+06 | NA |
| 2026-11-26 | m5-busy-all-run2 | Apple M5 (10 cores), all cores, busy | omp | `example_frame_001.ppm` (1) | 3 x 5 s | 3.03e9 | 5.04e+07 | NA |
| 2026-11-26 | m5-busy-all-run2 | Apple M5 (10 cores), all cores, busy | omp_armsha (x4 inside) | `example_frame_001.ppm` (1) | 3 x 5 s | 7.14e9 | 1.19e+08 | NA |
| 2026-11-26 | m5-busy-all-run2 | Apple M5 (10 cores), all cores, busy | omp_armsha (x8 inside) | `example_frame_001.ppm` (1) | 3 x 5 s | 7.44e9 | 1.24e+08 | NA |
| 2026-11-26 | m5-busy-all-run2 | Apple M5 (10 cores), all cores, busy | omp | `deti_4_2_37_original.pdf` (1) | 3 x 5 s | 3.28e9 | 5.47e+07 | NA |
| 2026-11-26 | m5-busy-all-run2 | Apple M5 (10 cores), all cores, busy | omp_armsha (x4 inside) | `deti_4_2_37_original.pdf` (1) | 3 x 5 s | 6.42e9 | 1.07e+08 | NA |
| 2026-11-26 | m5-busy-all-run2 | Apple M5 (10 cores), all cores, busy | omp_armsha (x8 inside) | `deti_4_2_37_original.pdf` (1) | 3 x 5 s | 7.22e9 | 1.2e+08 | NA |
| 2026-11-26 | m5-busy-all-run2 | Apple M5 (10 cores), all cores, busy | omp | `example_frame_001_original.png` (1) | 3 x 5 s | 2.59e9 | 4.32e+07 | NA |
| 2026-11-26 | m5-busy-all-run2 | Apple M5 (10 cores), all cores, busy | omp_armsha (x4 inside) | `example_frame_001_original.png` (1) | 3 x 5 s | 5.42e9 | 9.03e+07 | NA |
| 2026-11-26 | m5-busy-all-run2 | Apple M5 (10 cores), all cores, busy | omp_armsha (x8 inside) | `example_frame_001_original.png` (1) | 3 x 5 s | 5.37e9 | 8.95e+07 | NA |
| 2026-11-26 | m5-busy-all-run2 | Apple M5 (10 cores), all cores, busy | omp | `example_frame_001.ppm.gz` (1) | 3 x 5 s | 2.89e9 | 4.81e+07 | NA |
| 2026-11-26 | m5-busy-all-run2 | Apple M5 (10 cores), all cores, busy | omp_armsha (x4 inside) | `example_frame_001.ppm.gz` (1) | 3 x 5 s | 6.27e9 | 1.04e+08 | NA |
| 2026-11-26 | m5-busy-all-run2 | Apple M5 (10 cores), all cores, busy | omp_armsha (x8 inside) | `example_frame_001.ppm.gz` (1) | 3 x 5 s | 6.42e9 | 1.07e+08 | NA |
| 2026-11-25 | laptop-native | Intel Core i7-1355U (2P+8E, 12 threads), mode not recorded | scalar | `example_frame_001.ppm` (1) | 1 x 60 s | 9.23e8 | 1.54e+07 | NA |
| 2026-11-25 | laptop-native | Intel Core i7-1355U (2P+8E, 12 threads), mode not recorded | avx2 | `example_frame_001.ppm` (1) | 1 x 60 s | 2.38e9 | 3.97e+07 | NA |
| 2026-11-25 | laptop-native | Intel Core i7-1355U (2P+8E, 12 threads), mode not recorded | omp | `example_frame_001.ppm` (1) | 1 x 61 s | 1.16e10 | 1.93e+08 | NA |
| 2026-11-28 | i7-1355U-ac-balanced | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced | scalar | `example_frame_001.ppm` (1) | 3 x 60 s | 9.25e8 | 1.54e+07 | CPU 11.8 W, 1.31e6 attempts/J |
| 2026-11-28 | i7-1355U-ac-balanced | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced | avx2 | `example_frame_001.ppm` (1) | 3 x 60 s | 2.38e9 | 3.97e+07 | CPU 12.2 W, 3.25e6 attempts/J |
| 2026-11-28 | i7-1355U-ac-balanced | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced | omp | `example_frame_001.ppm` (1) | 3 x 61 s | 1.03e10 | 1.72e+08 | CPU 24.0 W, 7.15e6 attempts/J |
| 2026-11-28 | i7-1355U-ac-balanced | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced | scalar | `deti_4_2_37_original.pdf` (1) | 3 x 60 s | 9.31e8 | 1.55e+07 | CPU 11.8 W, 1.32e6 attempts/J |
| 2026-11-28 | i7-1355U-ac-balanced | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced | avx2 | `deti_4_2_37_original.pdf` (1) | 3 x 60 s | 2.56e9 | 4.26e+07 | CPU 12.3 W, 3.47e6 attempts/J |
| 2026-11-28 | i7-1355U-ac-balanced | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced | omp | `deti_4_2_37_original.pdf` (1) | 3 x 61 s | 1.11e10 | 1.85e+08 | CPU 24.0 W, 7.69e6 attempts/J |
| 2026-11-28 | i7-1355U-ac-balanced | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced | scalar | `example_frame_001_original.png` (1) | 3 x 60 s | 8.97e8 | 1.5e+07 | CPU 11.4 W, 1.31e6 attempts/J |
| 2026-11-28 | i7-1355U-ac-balanced | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced | avx2 | `example_frame_001_original.png` (1) | 3 x 60 s | 2.16e9 | 3.6e+07 | CPU 12.1 W, 2.97e6 attempts/J |
| 2026-11-28 | i7-1355U-ac-balanced | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced | omp | `example_frame_001_original.png` (1) | 3 x 62 s | 9.68e9 | 1.61e+08 | CPU 24.0 W, 6.72e6 attempts/J |
| 2026-11-28 | i7-1355U-ac-balanced | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced | scalar | `example_frame_001.ppm.gz` (1) | 3 x 60 s | 9.34e8 | 1.56e+07 | CPU 11.6 W, 1.34e6 attempts/J |
| 2026-11-28 | i7-1355U-ac-balanced | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced | avx2 | `example_frame_001.ppm.gz` (1) | 3 x 60 s | 2.56e9 | 4.26e+07 | CPU 12.3 W, 3.47e6 attempts/J |
| 2026-11-28 | i7-1355U-ac-balanced | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced | omp | `example_frame_001.ppm.gz` (1) | 3 x 61 s | 1.12e10 | 1.86e+08 | CPU 24.0 W, 7.75e6 attempts/J |
| 2026-11-28 | i7-1355U-ac-performance | Intel Core i7-1355U (2P+8E, 12 threads), AC, Performance | omp | `example_frame_001.ppm` (1) | 3 x 61 s | 1.02e10 | 1.7e+08 | CPU 24.0 W, 7.04e6 attempts/J |
| 2026-11-28 | i7-1355U-ac-powersaver | Intel Core i7-1355U (2P+8E, 12 threads), AC, Power Saver | omp | `example_frame_001.ppm` (1) | 3 x 61 s | 4.43e9 | 7.39e+07 | CPU 9.5 W, 7.71e6 attempts/J |
| 2026-11-28 | i7-1355U-battery-balanced | Intel Core i7-1355U (2P+8E, 12 threads), battery, Balanced | omp | `example_frame_001.ppm` (1) | 3 x 61 s | 6.61e9 | 1.1e+08 | CPU 12.7 W, 8.64e6 attempts/J |
| 2026-11-29 | i7-1355U-ac-balanced-t1 | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced, 1 thread | omp | `example_frame_001.ppm` (1) | 3 x 20 s | 2.38e9 | 3.97e+07 | CPU 12.2 W, 3.25e6 attempts/J |
| 2026-11-29 | i7-1355U-ac-balanced-t2 | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced, 2 threads | omp | `example_frame_001.ppm` (1) | 3 x 20 s | 4.75e9 | 7.91e+07 | CPU 18.1 W, 4.38e6 attempts/J |
| 2026-11-29 | i7-1355U-ac-balanced-t4 | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced, 4 threads | omp | `example_frame_001.ppm` (1) | 3 x 22 s | 6.65e9 | 1.11e+08 | CPU 22.3 W, 4.96e6 attempts/J |
| 2026-11-29 | i7-1355U-ac-balanced-t6 | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced, 6 threads | omp | `example_frame_001.ppm` (1) | 3 x 21 s | 8.29e9 | 1.38e+08 | CPU 24.7 W, 5.59e6 attempts/J |
| 2026-11-29 | i7-1355U-ac-balanced-t8 | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced, 8 threads | omp | `example_frame_001.ppm` (1) | 3 x 21 s | 9.36e9 | 1.56e+08 | CPU 24.0 W, 6.51e6 attempts/J |
| 2026-11-29 | i7-1355U-ac-balanced-t12 | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced, 12 threads | omp | `example_frame_001.ppm` (1) | 3 x 20 s | 1.04e10 | 1.74e+08 | CPU 24.0 W, 7.24e6 attempts/J |
| 2026-11-30 | i9-10940X-cpu | Intel Core i9-10940X (14 cores, 28 threads), GPU server | scalar | `example_frame_001.ppm` (1) | 3 x 60 s | 7.69e+08 | 1.28e+07 | NA (RAPL reading invalid) |
| 2026-11-30 | i9-10940X-cpu | Intel Core i9-10940X (14 cores, 28 threads), GPU server | avx2 | `example_frame_001.ppm` (1) | 3 x 60 s | 3.11e+09 | 5.18e+07 | NA (RAPL reading invalid) |
| 2026-11-30 | i9-10940X-cpu | Intel Core i9-10940X (14 cores, 28 threads), GPU server | avx512f | `example_frame_001.ppm` (1) | 3 x 60 s | 3.59e+09 | 5.98e+07 | NA (RAPL reading invalid) |
| 2026-11-30 | i9-10940X-cpu | Intel Core i9-10940X (14 cores, 28 threads), GPU server | omp | `example_frame_001.ppm` (1) | 3 x 60 s | 5.13e+10 | 8.54e+08 | NA (RAPL reading invalid) |
| 2026-11-30 | i9-10940X-cpu | Intel Core i9-10940X (14 cores, 28 threads), GPU server | omp | `deti_4_2_37_original.pdf` (1) | 3 x 60 s | 6.06e+10 | 1.01e+09 | NA (RAPL reading invalid) |
| 2026-11-30 | i9-10940X-cpu | Intel Core i9-10940X (14 cores, 28 threads), GPU server | omp | `example_frame_001_original.png` (1) | 3 x 60 s | 3.80e+10 | 6.33e+08 | NA (RAPL reading invalid) |
| 2026-11-30 | i9-10940X-cpu | Intel Core i9-10940X (14 cores, 28 threads), GPU server | omp | `example_frame_001.ppm.gz` (1) | 3 x 60 s | 6.08e+10 | 1.01e+09 | NA (RAPL reading invalid) |
| 2026-11-30 | i9-10940X-t1 | Intel Core i9-10940X (14 cores, 28 threads), GPU server, 1 threads | omp | `example_frame_001.ppm` (1) | 3 x 23 s | 3.57e+09 | 5.95e+07 | NA (RAPL reading invalid) |
| 2026-11-30 | i9-10940X-t2 | Intel Core i9-10940X (14 cores, 28 threads), GPU server, 2 threads | omp | `example_frame_001.ppm` (1) | 3 x 21 s | 6.81e+09 | 1.13e+08 | NA (RAPL reading invalid) |
| 2026-11-30 | i9-10940X-t4 | Intel Core i9-10940X (14 cores, 28 threads), GPU server, 4 threads | omp | `example_frame_001.ppm` (1) | 3 x 21 s | 1.32e+10 | 2.2e+08 | NA (RAPL reading invalid) |
| 2026-11-30 | i9-10940X-t8 | Intel Core i9-10940X (14 cores, 28 threads), GPU server, 8 threads | omp | `example_frame_001.ppm` (1) | 3 x 20 s | 2.63e+10 | 4.39e+08 | NA (RAPL reading invalid) |
| 2026-11-30 | i9-10940X-t14 | Intel Core i9-10940X (14 cores, 28 threads), GPU server, 14 threads | omp | `example_frame_001.ppm` (1) | 3 x 20 s | 4.48e+10 | 7.47e+08 | NA (RAPL reading invalid) |
| 2026-11-30 | i9-10940X-t20 | Intel Core i9-10940X (14 cores, 28 threads), GPU server, 20 threads | omp | `example_frame_001.ppm` (1) | 3 x 20 s | 4.76e+10 | 7.93e+08 | NA (RAPL reading invalid) |
| 2026-11-30 | i9-10940X-t28 | Intel Core i9-10940X (14 cores, 28 threads), GPU server, 28 threads | omp | `example_frame_001.ppm` (1) | 3 x 20 s | 5.13e+10 | 8.54e+08 | NA (RAPL reading invalid) |
| 2026-11-30 | i7-1355U-1P-clang_O2 | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced, 1 P-core, clang 18 -O2 | avx2 | `example_frame_001.ppm` (1) | 3 x 60 s | 2.47e+09 | 4.11e+07 | CPU 11.7 W, 3.51e+06 attempts/J |
| 2026-11-30 | i7-1355U-1P-clang_O3 | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced, 1 P-core, clang 18 -O3 | avx2 | `example_frame_001.ppm` (1) | 3 x 60 s | 2.55e+09 | 4.24e+07 | CPU 12.4 W, 3.42e+06 attempts/J |
| 2026-11-30 | i7-1355U-1P-gcc_O2 | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced, 1 P-core, gcc 13 -O2 | avx2 | `example_frame_001.ppm` (1) | 3 x 60 s | 2.13e+09 | 3.55e+07 | CPU 11.8 W, 3.01e+06 attempts/J |
| 2026-11-30 | i7-1355U-1P-gcc_O3 | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced, 1 P-core, gcc 13 -O3 | avx2 | `example_frame_001.ppm` (1) | 3 x 60 s | 2.37e+09 | 3.95e+07 | CPU 11.9 W, 3.33e+06 attempts/J |
| 2026-11-30 | i7-1355U-ac-balanced-1P | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced, 1 P-core (taskset) | avx2 | `example_frame_001.ppm` (1) | 3 x 60 s | 2.37e+09 | 3.95e+07 | CPU 11.8 W, 3.33e+06 attempts/J |
| 2026-11-30 | i7-1355U-ac-balanced-1E | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced, 1 E-core (taskset) | avx2 | `example_frame_001.ppm` (1) | 3 x 60 s | 9.39e+08 | 1.57e+07 | CPU 6.3 W, 2.48e+06 attempts/J |
| 2026-11-30 | i7-1355U-ac-balanced-1P | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced, 1 P-core (taskset) | shani | `example_frame_001.ppm` (1) | 3 x 60 s | 8.87e+08 | 1.48e+07 | CPU 5.1 W, 2.91e+06 attempts/J |
| 2026-11-30 | i7-1355U-ac-balanced-1P | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced, 1 P-core (taskset) | shani_x2 | `example_frame_001.ppm` (1) | 3 x 60 s | 1.13e+09 | 1.88e+07 | CPU 5.3 W, 3.54e+06 attempts/J |
| 2026-11-30 | i7-1355U-ac-balanced-1P | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced, 1 P-core (taskset) | shani_x4 | `example_frame_001.ppm` (1) | 3 x 60 s | 1.13e+09 | 1.88e+07 | CPU 5.5 W, 3.41e+06 attempts/J |
| 2026-11-30 | i7-1355U-ac-balanced-1E | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced, 1 E-core (taskset) | shani_x2 | `example_frame_001.ppm` (1) | 3 x 60 s | 1.63e+09 | 2.72e+07 | CPU 4.9 W, 5.57e+06 attempts/J |
| 2026-11-30 | rtx4090-mpi-rank0 | i9-10940X + RTX 4090, MPI 2 ranks (cuda + omp), rank 0 only | cuda | `example_frame_001.ppm` (1) | 3 x 60 s | 2.50e+12 | 4.16e+10 | see total |
| 2026-11-30 | rtx4090-mpi-rank1 | i9-10940X + RTX 4090, MPI 2 ranks (cuda + omp), rank 1 only | omp | `example_frame_001.ppm` (1) | 3 x 60 s | 5.00e+10 | 8.33e+08 | see total |
| 2026-11-30 | rtx4090-mpi | i9-10940X + RTX 4090, MPI 2 ranks (cuda + omp), total | mpi | `example_frame_001.ppm` (1) | 3 x 60 s | 2.55e+12 | 4.24e+10 | GPU 419 W, 1.01e+08 attempts/J (GPU energy only) |
| 2026-11-30 | rtx4090-mpi-rank0 | i9-10940X + RTX 4090, MPI 2 ranks (cuda + omp), rank 0 only | cuda | `deti_4_2_37_original.pdf` (1) | 3 x 60 s | 2.42e+12 | 4.03e+10 | see total |
| 2026-11-30 | rtx4090-mpi-rank1 | i9-10940X + RTX 4090, MPI 2 ranks (cuda + omp), rank 1 only | omp | `deti_4_2_37_original.pdf` (1) | 3 x 60 s | 6.03e+10 | 1e+09 | see total |
| 2026-11-30 | rtx4090-mpi | i9-10940X + RTX 4090, MPI 2 ranks (cuda + omp), total | mpi | `deti_4_2_37_original.pdf` (1) | 3 x 60 s | 2.48e+12 | 4.13e+10 | GPU 408 W, 1.01e+08 attempts/J (GPU energy only) |
| 2026-11-30 | rtx4090-mpi-rank0 | i9-10940X + RTX 4090, MPI 2 ranks (cuda + omp), rank 0 only | cuda | `example_frame_001_original.png` (1) | 3 x 60 s | 2.24e+12 | 3.73e+10 | see total |
| 2026-11-30 | rtx4090-mpi-rank1 | i9-10940X + RTX 4090, MPI 2 ranks (cuda + omp), rank 1 only | omp | `example_frame_001_original.png` (1) | 3 x 60 s | 4.15e+10 | 6.91e+08 | see total |
| 2026-11-30 | rtx4090-mpi | i9-10940X + RTX 4090, MPI 2 ranks (cuda + omp), total | mpi | `example_frame_001_original.png` (1) | 3 x 60 s | 2.28e+12 | 3.8e+10 | GPU 400 W, 9.45e+07 attempts/J (GPU energy only) |
| 2026-11-30 | rtx4090-mpi-rank0 | i9-10940X + RTX 4090, MPI 2 ranks (cuda + omp), rank 0 only | cuda | `example_frame_001.ppm.gz` (1) | 3 x 60 s | 2.46e+12 | 4.1e+10 | see total |
| 2026-11-30 | rtx4090-mpi-rank1 | i9-10940X + RTX 4090, MPI 2 ranks (cuda + omp), rank 1 only | omp | `example_frame_001.ppm.gz` (1) | 3 x 60 s | 6.02e+10 | 1e+09 | see total |
| 2026-11-30 | rtx4090-mpi | i9-10940X + RTX 4090, MPI 2 ranks (cuda + omp), total | mpi | `example_frame_001.ppm.gz` (1) | 3 x 60 s | 2.52e+12 | 4.2e+10 | GPU 397 W, 1.05e+08 attempts/J (GPU energy only) |
| 2026-11-30 | rtx4090-mpi-omp26-rank0 | i9-10940X + RTX 4090, MPI 2 ranks (cuda + omp, 26 threads), rank 0 only | cuda | `example_frame_001.ppm` (1) | 3 x 60 s | 2.48e+12 | 4.13e+10 | see total |
| 2026-11-30 | rtx4090-mpi-omp26-rank1 | i9-10940X + RTX 4090, MPI 2 ranks (cuda + omp, 26 threads), rank 1 only | omp | `example_frame_001.ppm` (1) | 3 x 60 s | 4.99e+10 | 8.32e+08 | see total |
| 2026-11-30 | rtx4090-mpi-omp26 | i9-10940X + RTX 4090, MPI 2 ranks (cuda + omp, 26 threads), total | mpi | `example_frame_001.ppm` (1) | 3 x 60 s | 2.53e+12 | 4.21e+10 | GPU 401 W, 1.05e+08 attempts/J (GPU energy only) |
| 2026-11-30 | i7-1355U-ac-balanced-all | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced, all 12 threads | omp_shani | `example_frame_001.ppm` (1) | 3 x 60 s | 1.23e+10 | 2.05e+08 | CPU 12.1 W, 1.69e+07 attempts/J |
| 2026-11-30 | i7-1355U-ac-balanced-all | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced, all 12 threads | omp_hybrid | `example_frame_001.ppm` (1) | 3 x 61 s | 1.22e+10 | 2.03e+08 | CPU 12.0 W, 1.67e+07 attempts/J |
| 2026-11-30 | i7-1355U-ac-balanced-all | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced, all 12 threads | omp_shani | `deti_4_2_37_original.pdf` (1) | 3 x 61 s | 8.22e+09 | 1.37e+08 | CPU 11.0 W, 1.24e+07 attempts/J |
| 2026-11-30 | i7-1355U-ac-balanced-all | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced, all 12 threads | omp_hybrid | `deti_4_2_37_original.pdf` (1) | 3 x 61 s | 8.93e+09 | 1.49e+08 | CPU 11.9 W, 1.25e+07 attempts/J |
| 2026-11-30 | i7-1355U-ac-balanced-all | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced, all 12 threads | omp_shani | `example_frame_001_original.png` (1) | 3 x 61 s | 1.07e+10 | 1.78e+08 | CPU 12.0 W, 1.49e+07 attempts/J |
| 2026-11-30 | i7-1355U-ac-balanced-all | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced, all 12 threads | omp_hybrid | `example_frame_001_original.png` (1) | 3 x 60 s | 1.07e+10 | 1.78e+08 | CPU 12.0 W, 1.46e+07 attempts/J |
| 2026-11-30 | i7-1355U-ac-balanced-all | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced, all 12 threads | omp_shani | `example_frame_001.ppm.gz` (1) | 3 x 61 s | 1.31e+10 | 2.19e+08 | CPU 12.0 W, 1.82e+07 attempts/J |
| 2026-11-30 | i7-1355U-ac-balanced-all | Intel Core i7-1355U (2P+8E, 12 threads), AC, Balanced, all 12 threads | omp_hybrid | `example_frame_001.ppm.gz` (1) | 3 x 61 s | 1.29e+10 | 2.15e+08 | CPU 12.0 W, 1.78e+07 attempts/J |
| 2026-11-30 | i7-12700H-ac-perf-1P | Intel Core i7-12700H (6P+8E, 20 threads), AC, Performance, 1 P-core (taskset) | avx2 | `example_frame_001.ppm` (1) | 3 x 60 s | 2.80e+09 | 4.67e+07 | CPU 23.0 W, 2.00e+06 attempts/J |
| 2026-11-30 | i7-12700H-ac-perf-1P | Intel Core i7-12700H (6P+8E, 20 threads), AC, Performance, 1 P-core (taskset) | shani | `example_frame_001.ppm` (1) | 3 x 60 s | 1.84e+09 | 3.07e+07 | CPU 20.3 W, 1.51e+06 attempts/J |
| 2026-11-30 | i7-12700H-ac-perf-1P | Intel Core i7-12700H (6P+8E, 20 threads), AC, Performance, 1 P-core (taskset) | shani_x2 | `example_frame_001.ppm` (1) | 3 x 60 s | 2.38e+09 | 3.97e+07 | CPU 22.6 W, 1.76e+06 attempts/J |
| 2026-11-30 | i7-12700H-ac-perf-1P | Intel Core i7-12700H (6P+8E, 20 threads), AC, Performance, 1 P-core (taskset) | shani_x4 | `example_frame_001.ppm` (1) | 3 x 60 s | 2.19e+09 | 3.65e+07 | CPU 21.3 W, 1.71e+06 attempts/J |
| 2026-11-30 | i7-12700H-ac-perf-1E | Intel Core i7-12700H (6P+8E, 20 threads), AC, Performance, 1 E-core (taskset) | avx2 | `example_frame_001.ppm` (1) | 3 x 60 s | 1.27e+09 | 2.12e+07 | CPU 9.3 W, 2.27e+06 attempts/J |
| 2026-11-30 | i7-12700H-ac-perf-1E | Intel Core i7-12700H (6P+8E, 20 threads), AC, Performance, 1 E-core (taskset) | shani_x2 | `example_frame_001.ppm` (1) | 3 x 60 s | 3.78e+09 | 6.31e+07 | CPU 10.0 W, 6.30e+06 attempts/J |
| 2026-11-30 | i7-12700H-ac-perf-all | Intel Core i7-12700H (6P+8E, 20 threads), AC, Performance, all 20 threads | omp | `example_frame_001.ppm` (1) | 3 x 61 s | 1.63e+10 | 2.71e+08 | CPU 38.0 W, 7.14e+06 attempts/J |
| 2026-11-30 | i7-12700H-ac-perf-all | Intel Core i7-12700H (6P+8E, 20 threads), AC, Performance, all 20 threads | omp_shani | `example_frame_001.ppm` (1) | 3 x 60 s | 3.00e+10 | 4.99e+08 | CPU 38.0 W, 1.31e+07 attempts/J |
| 2026-11-30 | i7-12700H-ac-perf-all | Intel Core i7-12700H (6P+8E, 20 threads), AC, Performance, all 20 threads | omp_hybrid | `example_frame_001.ppm` (1) | 3 x 60 s | 2.89e+10 | 4.82e+08 | CPU 38.0 W, 1.27e+07 attempts/J |
| 2026-11-30 | i7-12700H-ac-perf-all | Intel Core i7-12700H (6P+8E, 20 threads), AC, Performance, all 20 threads | omp | `deti_4_2_37_original.pdf` (1) | 3 x 61 s | 1.75e+10 | 2.91e+08 | CPU 38.0 W, 7.65e+06 attempts/J |
| 2026-11-30 | i7-12700H-ac-perf-all | Intel Core i7-12700H (6P+8E, 20 threads), AC, Performance, all 20 threads | omp_shani | `deti_4_2_37_original.pdf` (1) | 3 x 60 s | 2.52e+10 | 4.19e+08 | CPU 38.0 W, 1.10e+07 attempts/J |
| 2026-11-30 | i7-12700H-ac-perf-all | Intel Core i7-12700H (6P+8E, 20 threads), AC, Performance, all 20 threads | omp_hybrid | `deti_4_2_37_original.pdf` (1) | 3 x 60 s | 2.67e+10 | 4.45e+08 | CPU 38.0 W, 1.17e+07 attempts/J |
| 2026-11-30 | i7-12700H-ac-perf-all | Intel Core i7-12700H (6P+8E, 20 threads), AC, Performance, all 20 threads | omp | `example_frame_001_original.png` (1) | 3 x 61 s | 1.49e+10 | 2.48e+08 | CPU 38.0 W, 6.53e+06 attempts/J |
| 2026-11-30 | i7-12700H-ac-perf-all | Intel Core i7-12700H (6P+8E, 20 threads), AC, Performance, all 20 threads | omp_shani | `example_frame_001_original.png` (1) | 3 x 61 s | 2.28e+10 | 3.81e+08 | CPU 38.0 W, 1.00e+07 attempts/J |
| 2026-11-30 | i7-12700H-ac-perf-all | Intel Core i7-12700H (6P+8E, 20 threads), AC, Performance, all 20 threads | omp_hybrid | `example_frame_001_original.png` (1) | 3 x 61 s | 2.26e+10 | 3.77e+08 | CPU 38.0 W, 9.91e+06 attempts/J |
| 2026-11-30 | i7-12700H-ac-perf-all | Intel Core i7-12700H (6P+8E, 20 threads), AC, Performance, all 20 threads | omp | `example_frame_001.ppm.gz` (1) | 3 x 61 s | 1.75e+10 | 2.92e+08 | CPU 38.0 W, 7.69e+06 attempts/J |
| 2026-11-30 | i7-12700H-ac-perf-all | Intel Core i7-12700H (6P+8E, 20 threads), AC, Performance, all 20 threads | omp_shani | `example_frame_001.ppm.gz` (1) | 3 x 60 s | 3.31e+10 | 5.51e+08 | CPU 38.0 W, 1.45e+07 attempts/J |
| 2026-11-30 | i7-12700H-ac-perf-all | Intel Core i7-12700H (6P+8E, 20 threads), AC, Performance, all 20 threads | omp_hybrid | `example_frame_001.ppm.gz` (1) | 3 x 60 s | 3.23e+10 | 5.38e+08 | CPU 38.0 W, 1.41e+07 attempts/J |
| 2026-11-30 | i7-12700H-ac-perf-1P-gcc_O2 | Intel Core i7-12700H (6P+8E, 20 threads), AC, Performance, 1 P-core, gcc -O2 | avx2 | `example_frame_001.ppm` (1) | 3 x 60 s | 2.39e+09 | 3.98e+07 | CPU 22.2 W, 1.79e+06 attempts/J |
| 2026-11-30 | i7-12700H-ac-perf-1P-clang_O2 | Intel Core i7-12700H (6P+8E, 20 threads), AC, Performance, 1 P-core, clang -O2 | avx2 | `example_frame_001.ppm` (1) | 3 x 60 s | 2.84e+09 | 4.73e+07 | CPU 22.9 W, 2.07e+06 attempts/J |
| 2026-11-30 | i7-12700H-ac-perf-1P-clang_O3 | Intel Core i7-12700H (6P+8E, 20 threads), AC, Performance, 1 P-core, clang -O3 | avx2 | `example_frame_001.ppm` (1) | 3 x 60 s | 2.93e+09 | 4.88e+07 | CPU 23.3 W, 2.10e+06 attempts/J |
| 2026-12-02 | m5-cool-1P | Apple M5 (MacBook Air, fanless), AC, 1 core, started cool | neon | `example_frame_001.ppm` (1) | 3 x 60 s | 1.98e9 | 3.3e+07 | NA |
| 2026-12-02 | m5-cool-1P | Apple M5 (MacBook Air, fanless), AC, 1 core, started cool | armsha_x8 | `example_frame_001.ppm` (1) | 3 x 60 s | 3.90e9 | 6.5e+07 | NA |
| 2026-12-02 | m5-cool-all | Apple M5 (MacBook Air, fanless), AC, 10 cores, started cool | omp | `example_frame_001.ppm` (1) | 3 x 60 s | 1.22e10 | 2.03e+08 | NA |
| 2026-12-02 | m5-cool-all | Apple M5 (MacBook Air, fanless), AC, 10 cores, started cool | omp | `deti_4_2_37_original.pdf` (1) | 3 x 60 s | 1.28e10 | 2.14e+08 | NA |
| 2026-12-02 | m5-cool1-all | Apple M5 (MacBook Air, fanless), AC, 10 cores, started cool | omp | `example_frame_001_original.png` (1) | 3 x (5 min cool + 60 s) | 1.24e10 | 2.06e+08 | NA |
| 2026-12-02 | m5-cool1-all | Apple M5 (MacBook Air, fanless), AC, 10 cores, started cool | omp | `example_frame_001.ppm.gz` (1) | 3 x (5 min cool + 60 s) | 1.34e10 | 2.23e+08 | NA |
| 2026-12-02 | m5-cool1-all | Apple M5 (MacBook Air, fanless), AC, 10 cores, started cool | omp_armsha | `example_frame_001.ppm` (1) | 3 x (5 min cool + 60 s); slow run 6.85e9 | 2.74e10 | 4.57e+08 | NA |
| 2026-12-02 | m5-cool1-all | Apple M5 (MacBook Air, fanless), AC, 10 cores, started cool | omp_armsha | `deti_4_2_37_original.pdf` (1) | 3 x (5 min cool + 60 s); fast run 2.44e10 | 6.60e9 | 1.1e+08 | NA |
| 2026-12-02 | m5-cool1-all | Apple M5 (MacBook Air, fanless), AC, 10 cores, started cool | omp_armsha | `example_frame_001_original.png` (1) | 3 x (5 min cool + 60 s); slow run 1.42e10 | 2.52e10 | 4.2e+08 | NA |
| 2026-12-02 | m5-cool1-all | Apple M5 (MacBook Air, fanless), AC, 10 cores, started cool | omp_armsha | `example_frame_001.ppm.gz` (1) | 3 x (5 min cool + 60 s); fast run 2.66e10 | 7.05e9 | 1.17e+08 | NA |

cloud-vm: 5 s test runs. thinkpad: report-quality runs (`-B 60 -r 3`, raw data in `results.csv`); runs within 0.4 % of each other;
≈ 6.4 min and ≈ 15 kJ per 32-bit hit; power is the whole CPU package (other cores, integrated GPU), not only this program;
one run found a real 32-bit hit by chance. Laptop power profile not recorded (Balanced vs Performance may change the result).

m5-busy (2026-11-26, ARM SHA1 on the M5, built with `-mcpu=native`): on AC power, Low Power Mode off, but the Mac was busy
(Claude app, then macOS background services, load average up to ~20-29 on 10 cores), so the absolute numbers are low
(omp 2.6-3.3e9 vs 7.10e9 in the quiet run of 2026-11-25); the engines ran in turn in every round (single runs of 5 s, order
reversed in round 2), so the comparison between engines is fair. Raw runs in `results.csv` (labels `m5-busy-*`; the all-cores
run1 was even busier and is only in the CSV). `m5-busy-1core-march-native`: neon built with the old `-march=native` flags,
same speed as the new build.

i7-1355U (2026-11-25 and 2026-11-28/29, Ubuntu, same laptop as the WebAssembly runs in [Group 2](group2.md); 2 P-cores
with hyper-threading + 8 E-cores = 12 threads; raw runs in `results.csv`): `laptop-native` = first single 60 s runs, power
mode not recorded, no energy. `i7-1355U-ac-balanced`: all 4 formats, 3 x 60 s each, RAPL energy (whole CPU package).
- avx2 vs scalar: 2.6-2.8x (PPM, PDF, GZIP), 2.4x (PNG); omp vs avx2: 4.3-4.5x; omp vs scalar: 10.8-12.0x.
- The first omp run of every set is faster (1.05-1.23e10 at ~29 W) than the next two (~24 W): turbo boost (PL2) at the
  start, then the sustained power limit; the median is the sustained speed. PPM omp on AC/Balanced: ≈ 25 s and ≈ 600 J per
  32-bit hit.
- Power modes (PPM, omp, 12 threads): Performance = Balanced (both held at ~24 W); Power Saver 0.43x the speed at 9.5 W;
  battery + Balanced 0.64x the speed at 12.7 W, the best attempts/J (8.64e6, 1.21x AC/Balanced).
- OpenMP scaling (`-t1`..`-t12`, 3 x 20 s each, AC/Balanced): 1, 2, 4, 6, 8, 12 threads = 1.00, 2.00, 2.79, 3.48, 3.93,
  4.37x one thread (1 thread = the avx2 speed); 2 threads double it, then each extra thread adds less and the package reaches its ~24 W limit at
  6 threads, so attempts/J keeps rising with threads (3.25e6 -> 7.24e6).

i7-1355U, compilers (2026-11-30, `-1P-*` labels): `avx2` on 1 P-core (`taskset -c 0`), PPM, 3 x 60 s, AC/Balanced, built
with `make CC=... ` and the `-O` level changed (everything else as in the makefile, `-march=native`):

| Build | Attempts/min | vs gcc -O3 (the makefile default) |
|---|---|---|
| gcc 13 -O2 | 2.13e9 | 0.90x |
| gcc 13 -O3 | 2.37e9 | 1.00x |
| clang 18 -O2 | 2.47e9 | 1.04x |
| clang 18 -O3 | 2.55e9 | 1.08x |

- The SHA1 inner loop is the same C code for both; clang -O3 is the fastest (+8 % over the default gcc -O3), and -O3 helps
  gcc much more (+11 %) than clang (+3 %). Energy per attempt follows speed (same ~12 W). The makefile keeps gcc -O3
  (the default `cc` on Linux); the difference is small next to the engine choice (avx2 = 2.6x scalar).

i7-1355U, SHA-NI (2026-11-30, AC/Balanced, PPM unless noted, 3 x 60 s; 1-core runs pinned with `taskset -c 0` = P-core,
`taskset -c 4` = E-core):
- 1 P-core: shani 8.87e8, shani_x2 1.13e9, shani_x4 1.13e9 vs avx2 2.37e9: SHA-NI is 0.48x AVX2 on a P-core (as on the
  Core Ultra 7: the P-core's SHA unit is the limit), but at 5.3 W instead of 11.8 W, so attempts/J is about the same
  (3.54e6 vs 3.33e6).
- 1 E-core: shani_x2 1.63e9 vs avx2 9.39e8 = 1.74x, and 2.25x the attempts/J (5.57e6 vs 2.48e6).
- All 12 threads, 4 formats (`-all`; `omp` from 2026-11-28 for comparison):

| File | omp (AVX2) | omp_shani | omp_hybrid | omp_shani vs omp | attempts/J omp → omp_shani |
|---|---|---|---|---|---|
| PPM | 1.03e10 | 1.23e10 | 1.22e10 | 1.19x | 7.15e6 → 1.69e7 (2.4x) |
| PDF | 1.11e10 | 8.22e9 | 8.93e9 | 0.74x | 7.69e6 → 1.24e7 (1.6x) |
| PNG | 9.68e9 | 1.07e10 | 1.07e10 | 1.11x | 6.72e6 → 1.49e7 (2.2x) |
| GZIP | 1.12e10 | 1.31e10 | 1.29e10 | 1.17x | 7.75e6 → 1.82e7 (2.3x) |

- With SHA-NI the package stays at ~12 W (omp: ~24 W, its power limit), so on this laptop SHA-NI is +11..19 % faster and
  2.2..2.4x more efficient on PPM/PNG/GZIP. The PDF is slower: its digits are at byte 16 of the tail chunk, so SHA-NI
  takes the generic path (no precomputed rounds, see SD in [Group 2](group2.md)), as on the Core Ultra 7.
- `omp_hybrid` (avx2 on the 2 P-cores) ≈ `omp_shani` here (PDF +9 %, the others within 2 %): with only 2 P-cores the
  choice for them matters little; on the Core Ultra 7 (6 P-cores) it was +72 % over `omp`.
- Caveat: `omp` and the SHA-NI runs are 2 days apart (same mode and power source).

i9-10940X, the CPU of the GPU server (2026-11-30, Ubuntu 26.04, 14 cores / 28 threads, PPM unless noted, `i9-10940X-*`
labels). The CPU energy column of these runs (~1.2 W at full load) is not a real package reading, so it is not used; the
GPU column is the idle RTX 4090 (~9 W).
- First AVX-512 measurement: avx512f 3.59e9 vs avx2 3.11e9 = 1.15x (16 lanes vs 8; not 2x, the core clocks down with
  512-bit instructions); avx2 = 4.0x scalar (7.69e8). `omp` uses avx512f inside.
- OpenMP scaling (`-t1`..`-t28`, 3 x 20 s): 1, 2, 4, 8, 14, 20, 28 threads = 1.00, 1.91, 3.70, 7.37, 12.5, 13.3, 14.4x one
  thread (3.57e9): almost linear up to the 14 physical cores, hyper-threading adds 15 % more.
- omp, 28 threads, 4 formats: PPM 5.13e10, PDF 6.06e10, PNG 3.80e10, GZIP 6.08e10 attempts/min; the RTX 4090 (`cuda`) is
  ~49x the whole CPU on the PPM.

MPI on the GPU server (2026-11-30, `mpirun -np 2 --bind-to none ./sha1_mpi -E cuda,omp -B 60 -r 3`, `rtx4090-mpi*`
labels): rank 0 = `cuda`, rank 1 = `omp` (28 threads; one thread also feeds the GPU); the total is the sum of the ranks.
Energy: only the GPU (NVML), CPU energy NA.

| File | MPI total | cuda rank | omp rank | cuda alone (date) | Total vs cuda alone |
|---|---|---|---|---|---|
| PPM | 2.55e12 | 2.50e12 | 5.00e10 | 2.50e12 (11-23) | +1.8 % |
| PDF | 2.48e12 | 2.42e12 | 6.03e10 | 2.48e12 (11-23, `rtx4090-pdf`) | -0.1 % |
| PNG | 2.28e12 | 2.24e12 | 4.15e10 | 2.32e12 (11-25, `rtx4090-late-digits`) | -1.9 % |
| GZIP | 2.52e12 | 2.46e12 | 6.02e10 | 2.53e12 (11-25, `rtx4090-late-digits`) | -0.3 % |
| PPM, omp 26 threads | 2.53e12 | 2.48e12 | 4.99e10 | 2.50e12 | +1.1 % |

- The CPU rank adds 1.6..2.5 % of the GPU's speed, but the cuda rank loses about as much (the CPU thread that launches the
  kernels shares the cores with the omp rank), so only the PPM shows a gain; leaving 2 threads free (omp 26) did not help.
- Caveat: "cuda alone" runs are from 5-7 days earlier (different temperature/clocks); a back-to-back cuda-alone run would
  be the fair comparison. Conclusion: on this server the GPU is ~50x the CPU, so GPU + CPU with MPI is not worth it.

i7-12700H (2026-11-30, `bench_all.sh`, AC, Performance mode, 3 x 60 s, `i7-12700H-ac-perf-*` labels; 6 P-cores with
hyper-threading + 8 E-cores = 20 threads; RAPL energy = whole CPU package). Single-core runs pinned with `taskset`.
- 1 P-core (PPM): avx2 2.80e9; shani 1.84e9 (0.66x), shani_x2 2.38e9 (0.85x), shani_x4 2.19e9 (0.78x). SHA-NI is
  slower than AVX2 on a P-core, as on the Core Ultra 7 and the i7-1355U, and here it does not save power (20-23 W for
  all of them, the package runs at the Performance-mode clock), so avx2 also has the best attempts/J (2.00e6).
- 1 E-core (PPM): shani_x2 3.78e9 vs avx2 1.27e9 = 2.98x, at ~10 W: 6.30e6 attempts/J (2.8x avx2 on the same core,
  3.2x avx2 on a P-core). One E-core with SHA-NI is 1.35x faster than one P-core with AVX2.
- All 20 threads, 4 formats:

| File | omp (AVX2) | omp_shani | omp_hybrid | omp_shani vs omp | attempts/J omp → omp_shani |
|---|---|---|---|---|---|
| PPM | 1.63e10 | 3.00e10 | 2.89e10 | 1.84x | 7.14e6 → 1.31e7 |
| PDF | 1.75e10 | 2.52e10 | 2.67e10 | 1.44x | 7.65e6 → 1.10e7 |
| PNG | 1.49e10 | 2.28e10 | 2.26e10 | 1.53x | 6.53e6 → 1.00e7 |
| GZIP | 1.75e10 | 3.31e10 | 3.23e10 | 1.89x | 7.69e6 → 1.45e7 |

- All three run at the package power limit (38 W), so attempts/J follows speed. With 8 E-cores (vs 2P+8E on the
  i7-1355U, where SHA-NI was only +11..19 %) SHA-NI gives 1.4-1.9x here; the PDF gains least (generic SHA-NI path, digits
  at byte 16). `omp_hybrid` (avx2 on the P-cores) ≈ `omp_shani`: PDF +6 %, the others -1..-4 %.
- PPM omp_shani: ≈ 8.6 s and ≈ 330 J per 32-bit hit (omp: ≈ 16 s, ≈ 600 J).

i7-12700H, compilers (`-1P-*` labels, avx2 on 1 P-core, PPM; the gcc -O3 row is `i7-12700H-ac-perf-1P` avx2, the
makefile default):

| Build | Attempts/min | vs gcc -O3 |
|---|---|---|
| gcc -O2 | 2.39e9 | 0.85x |
| gcc -O3 | 2.80e9 | 1.00x |
| clang -O2 | 2.84e9 | 1.01x |
| clang -O3 | 2.93e9 | 1.05x |

- Same ordering as on the i7-1355U (clang -O3 fastest, -O3 matters much more for gcc: +17 % here, +11 % there).
- Caveat: the CSV does not store which CPU `taskset` used; `bench_all.sh` picks one CPU per distinct `lscpu` MAXMHZ, and
  on this CPU the P-cores report two values (4700 and 4600 MHz), so check that the `-1E` runs really ran on an E-core
  (the numbers, ~10 W and SHA-NI 3x AVX2, look like an E-core).

Core Ultra 7 255H + RTX 5060 Laptop GPU (André's laptop, 2026-12-01, AC, Performance, 3 x 60 s, `ultra7-perf-ac-gpu` and
`ultra7-perf-ac-mpi*` labels; GPU energy summed from NVML power samples every 100 ms, because NVML's total energy counter
is wrong on this GPU; the earlier wrong GPU energy values of this laptop are NA in `results.csv`):

| File | cuda alone | MPI total (cuda + omp_hybrid) | cuda rank | omp_hybrid rank | Total vs cuda alone |
|---|---|---|---|---|---|
| PPM | 5.10e11 | 4.88e11 | 4.54e11 | 3.29e10 | -4.3 % |
| PDF | 5.12e11 | 4.92e11 | 4.65e11 | 2.71e10 | -3.9 % |
| PNG | 4.78e11 | 4.57e11 | 4.31e11 | 2.60e10 | -4.4 % |
| GZIP | 5.13e11 | 4.89e11 | 4.54e11 | 3.51e10 | -4.7 % |

- `cuda` alone: 4.8..5.1e11 attempts/min at ~65 W GPU, 1.2..1.3e8 attempts/J (GPU), ~1/5 of the RTX 4090.
- MPI is slower than the GPU alone on every format (same day, back to back): the CPU rank adds 5..7 %, but the GPU drops
  from ~65 W to ~52 W and the cuda rank loses ~11 % (CPU and GPU share one power and cooling budget in a laptop).
  Same conclusion as on the RTX 4090 server: GPU + CPU with MPI on one machine is not worth it.

m5-perf-ac and m5-cool (2026-12-01/02, Apple M5 in a MacBook Air, which has no fan; on AC power, Low Power Mode off,
built with `-mcpu=native` and `METAL=1`; no RAPL, so no energy; raw runs in `results.csv`):
- `m5-perf-ac-*`: `bench_all_mac.sh` (the macOS copy of `bench_all.sh`: no core pinning, Metal added), every engine on the
  4 formats, 3 x 60 s each, 10 s apart, 2 h 10 min without a break. The CPU results are 30-55 % below the cool runs and
  very noisy (up to 79 % between the 3 runs), Metal ~16 % low: the fanless Mac gets hot and lowers its clocks (no thermal
  warning is logged). These rows show the *sustained* speed under hours of load, not the speed of the chip.
- `m5-cool-*` (table above): the engines from that run that came out low, rerun with the Mac cool. `m5-cool-*`: 3 min pause
  before each set of 3 x 60 s; the 1-core runs and the first two `omp` sets are steady (within 2-7 %), but later all-core
  sets slowed down within the set, so those were removed from the CSV and redone as `m5-cool1-*`: each 60 s run started
  after 5 min of cooling (`omp` then within 2 %).
- `omp_armsha` has two speeds on the M5: ~2.4-2.8e10 attempts/min (all 10 threads at ~85-90 % CPU) and, in 7 of 21 runs
  of 60 s, ~6.6e9 for the whole run (once 1.4e10); not heat (also right after 5 min of cooling) and not the load at the
  start; 12 more runs (15 and 40 s) were all fast. Not explained; the fast speed is the chip's capability, so it is the one
  to compare (2.0-2.2x `omp`); the medians above include the slow runs.
