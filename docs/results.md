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
| 2026-11-23 | m5 | Apple M5 (10 cores), on battery, Low Power Mode off | scalar | `example_frame_001.ppm` (1) | 3 x 3 s | 1.13e9 | 1.88e7 | NA (no RAPL) |
| 2026-11-23 | m5 | Apple M5 (10 cores), on battery, Low Power Mode off | neon | `example_frame_001.ppm` (1) | 3 x 3 s | 1.93e9 | 3.21e7 | NA (no RAPL) |
| 2026-11-24 | rtx5060-before | Intel Core Ultra 7 255H + NVIDIA GeForce RTX 5060 Laptop GPU | cuda | `example_frame_001_original.png` (1), digits at byte 0 | 2 x (3 x 10 s) | 4.48e11 | 7.46e9 | NA |
| 2026-11-24 | rtx5060-after | Intel Core Ultra 7 255H + NVIDIA GeForce RTX 5060 Laptop GPU | cuda | `example_frame_001_original.png` (1), digits at byte 27 | 2 x (3 x 10 s) | 4.67e11 | 7.78e9 | NA (+4.3 %) |
| 2026-11-24 | rtx5060-before | Intel Core Ultra 7 255H + NVIDIA GeForce RTX 5060 Laptop GPU | cuda | `example_frame_001.ppm.gz` (1), digits at byte 0 | 2 x (3 x 10 s) | 4.71e11 | 7.86e9 | NA |
| 2026-11-24 | rtx5060-after | Intel Core Ultra 7 255H + NVIDIA GeForce RTX 5060 Laptop GPU | cuda | `example_frame_001.ppm.gz` (1), digits at byte 32 | 2 x (3 x 10 s) | 4.99e11 | 8.31e9 | NA (+5.8 %) |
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
