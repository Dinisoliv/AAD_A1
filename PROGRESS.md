# AAD_A1: progress log

Goal: change a few bytes near the end of a file so that its SHA1 ends in 32 zero bits (`...00000000`),
then do the same search with many engines (scalar, SIMD, CUDA, ...) and measure attempts/min.
Task list and "done when" criteria: see `WORK_PLAN.md`.

AI use: Rafael's code is written with Claude (AI assistant) in a co-working way: decisions are taken together,
Claude writes and explains, Rafael reviews and tests every step.

Legend: ✅ done · 🔄 in progress · ⏳ next · ⬜ todo

## Overview

| Part | Done | In progress | Todo | Who |
|---|---|---|---|---|
| Common part | ✅ 6 of 6 tasks | 0 | 0 | Rafael |
| Group 1: CPU SIMD line | 6 of 8 (PDF, PPM, AVX/NEON, OpenMP, CPU energy, other framework: Metal) | 2 (AVX-512 untested; server + clients: across machines to do) | 0 | Rafael + Guilherme |
| Group 2: GPU line | 5 of 8 (PNG front-end, GZIP extra file type, CUDA engine, CUDA tuning, GPU energy: branch `cuda-engine`, PR into `main`) | 0 | 3 | Dinis + André |
| Unassigned | 0 of 2 | 0 | 2 | |
| Planning | work plan + ideas list | | | Dinis |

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

---

## Common part

| Task (`WORK_PLAN.md`) | Status | Step | Files |
|---|---|---|---|
| File I/O core | ✅ read file, SHA1 + padding, midstate + tail, `apply_counter`, `save_file` | 2, 3, 4, 5 | `aad_file_core.h`, `sha1_file.c` |
| Engine interface + `write_nonce` | ✅ (the CUDA engine uses it unchanged: `write_nonce` once per GPU thread) | 4 | `aad_search.h` |
| Scalar engine | ✅ | 5 | `aad_engine_scalar.h`, `aad_engines.h`, `aad_formats.h`, `sha1_search.c` |
| Correctness tests | ✅ `search_tests` (27 checks, ~0.5 s); every engine in `aad_engines.h` is compared with scalar automatically | 6 | `search_tests.c` |
| Benchmark harness | ✅ `sha1_search -B` (energy tested on the ThinkPad: RAPL works) | 7 | `aad_bench.h`, `sha1_search.c` |
| Build setup | ✅ `make`, `make test`, `make bench`, `make clean` · ✅ macOS build added (Linux flags unchanged; see Group 1: NEON on Apple M5) | 8 | `makefile` |

### Common part: step details

### Step 1: understand the problem

- SHA1 cannot be reversed, so we **brute-force** it: change a small field (the **nonce**), hash, check, repeat.
  Each attempt has a 1 in 2^32 chance, so we expect ~4.3 billion attempts per file.
- SHA1 processes the file in **64-byte chunks**, updating a 5-word state (`sha1_update()` does one chunk).
- 32 trailing zero bits means the last 8 hex digits are 0, i.e. **`hash[4] == 0`**.
- Where the nonce goes: PDF (comment before `startxref`), PNG (`tEXt` chunk + CRC), PPM (pixel LSBs).

### Step 2: full-file SHA1

**What:** compute the SHA1 of a whole file ourselves, identical to `sha1sum`.

**How:**
- `load_file()` reads the whole file into memory (`fseek`/`ftell` for the size, one `malloc` + `fread`),
  with 64 spare bytes for later edits.
- `bytes_to_words()` turns 64 bytes into 16 **big-endian** words (bytes `12 34 56 78` become `0x12345678`).
- `sha1_buffer()`: initial values, then every full chunk, then the leftover bytes + padding
  (`0x80`, zeros until position 56 of a chunk, file size **in bits** as 8 big-endian bytes; this needs 2 chunks
  if 56 or more bytes are left over).
- `sha1_to_hex()` prints the 5 words like `sha1sum`.

**Decisions:**
- A1: load the whole file in memory (small files; we will modify and save them later).
- B2: build words with shifts (clear and portable; it only runs at setup, not in the search loop).

**Test:** `./sha1_file FILE...` output is identical to `sha1sum` for the examples and for sizes
0, 1, 55, 56, 57, 63, 64, 65, 119, 120, 128 bytes (the padding edge cases).

**Commit:** `Add file I/O core with full-file SHA1 matching sha1sum`

### Step 3: midstate + tail

**What:** the biggest speed-up. Only bytes near the end change, so everything before the nonce is hashed **once**.

```
file:  [chunk 0] ... [chunk K-1] | [chunk K ... end of file + padding]
        hashed once -> midstate     the tail: re-hashed on every attempt
```
Chunk K is the one containing the first nonce byte. One attempt = midstate + 1 to 4 tail chunks,
instead of hashing the whole file.

**How:**
- `search_job_t` (in `aad_search.h`) holds `midstate[5]`, `tail[]`, `n_tail_chunks`, `tail_file_offset`,
  `tail_file_size`. In step 4 the nonce description is added here, and this struct becomes what every engine receives.
- `tail_set_byte()` / `tail_get_byte()` change or read one byte inside the big-endian words:
  byte `pos` is in word `pos/4`, at bit shift `8*(3 - pos%4)`.
- `build_job(file, nonce_offset, job)`: tail starts at `nonce_offset - nonce_offset % 64`; the number of tail chunks
  is `(file bytes + 1 + 8 + 63) / 64`; midstate = the `sha1_buffer()` loop stopped at the tail;
  tail = rest of the file + `0x80` + zeros + bit length. It refuses if more than 4 chunks are needed.
- `job_hash(job, tail, hash)` = **one attempt**: copy the midstate, `sha1_update()` every tail chunk.

**Decisions:**
- D2: tail stored as big-endian words ready for `sha1_update()` (no conversion per attempt; same layout later for SIMD/CUDA).
- E1: fixed maximum of 4 tail chunks inside the struct (no `malloc`; easy to copy per thread/engine).
- `aad_search.h` is separate from `aad_file_core.h` so that engines (and CUDA code) can use the job without the file code.

**Test** (now part of `search_tests`, step 6): `./test_midstate FILE... 2>/dev/null`: for every nonce position in the last 300 bytes of each example file,
`job_hash()` equals `sha1_buffer()` (1 to 4 tail chunks), positions needing more than 4 chunks are rejected,
and the byte helpers round-trip correctly.

**Commit:** `Add midstate and tail template (search_job_t) with test`

### Step 4: engine interface + nonce

**What:** the contract between the file part (front-ends) and every engine (scalar, SIMD, CUDA, OpenMP, MPI, ...).

**How (all in `aad_search.h`, the struct `search_job_t` gained the fields below):**
- **Counter → nonce bytes:** nonce byte `i` = `nonce_base[i]` + digit `i` of the counter in base `radix`
  (last digit in the last byte). PDF: radix 10, base `'0'`. PPM: radix 2, base `byte & 0xFE`. PNG: printable radix + CRC.
- `write_nonce(job, tail, counter)` writes all digits (divisions; once at the start or once per GPU thread).
- `next_nonce(job, tail)` = counter + 1 like an odometer: bump the last digit, carry only when it reaches `radix`.
- **Engine signature** `search_engine_t`: `engine(job, first, count, hits[], max_hits)` searches
  `first .. first+count-1`, stores winning counters, returns the number of hits. Splitting work = different ranges.
- **Hit:** `(hash[4] & hit_mask(zero_bits)) == 0`; `zero_bits` = 32 for real, e.g. 16 for fast tests.
- **PNG CRC:** `crc_pos`, `crc_from`, `crc_init` in the job; `update_tail_crc()` is called by `write_nonce`/`next_nonce`,
  so every engine supports PNG automatically. If the CRC coverage starts before the tail, that part is precomputed once.
- `AAD_HD` macro: the helpers compile on the CPU and, under `nvcc`, also as `__host__ __device__` for CUDA kernels.
- In `aad_file_core.h`: `job_set_nonce()` (digits, radix, base, zero_bits, with checks), `job_enable_crc()`,
  `apply_counter()` (winning counter → final file bytes).

**Decisions:**
- G1: one general "digits in base N" rule (engines never know the file format; works in CUDA, no function pointers).
- H2: `write_nonce` once + `next_nonce` odometer in loops (no divisions per attempt).
- I1: engines search a counter range and return winning counters (easy to split across threads/GPUs/machines, easy to benchmark).
- J1: PNG CRC handled inside the job (every engine supports PNG for free; no cost for PDF/PPM).
- K1: `zero_bits` in the job (fast tests with fewer bits).

**Test** (now part of `search_tests`, step 6): `./test_nonce` (from AAD_A1): `hit_mask` values; teacher's PDF template + counter `004051364713` gives
`f04350e8...00000000` and `apply_counter` rebuilds `deti_4_2_37_final.pdf` byte by byte; odometer = divisions for PDF
(carries, wrap-around) and PPM (40 bits); PNG: rewriting the teacher's `tEXt` text recomputes exactly its CRC
and keeps the hash `45f68fdc...00000000`; odometer + CRC agree. Not yet compiled with `nvcc` (no CUDA machine used yet).

**Commit:** `Add engine interface with nonce writer, odometer and PNG CRC`

### Step 5: scalar engine + search program

**What:** the first real search: one CPU core, no SIMD. The baseline for every other engine.

**How:**
- `search_scalar()` (`aad_engine_scalar.h`): copies the tail, `write_nonce(first)` once, then for each counter:
  midstate → `sha1_update` on each tail chunk → hit if `(hash[4] & mask) == 0` → `next_nonce()`.
  It never modifies `job->tail`, so many engines/threads can share one job.
- `aad_engines.h`: the list of engines `{ name, function, batch }` and `find_engine()`.
  New engines (avx, cuda, ...) = one header + one line in the list.
- `aad_formats.h`: `prepare_ppm()` checks the P6 header (`%n` gives the header length) and the file size,
  puts the nonce in the LSB of the last RGB bytes (radix 2, base `byte & 0xFE`); `prepare_file()` picks the front-end
  by extension.
- `sha1_search.c`: options `-e -z -s -o`; runs the engine on batches of 2^20 counters, prints progress every 10 s;
  on a hit: `apply_counter`, **independent full `sha1_buffer` check of the whole file**, `save_file` to `NAME_final.ext`,
  prints the hash like `sha1sum`.
- `save_file()` added to `aad_file_core.h` (checks `fclose`, where a full disk shows up).

**Decisions:**
- L1: a minimal PPM front-end now (Group 1 extends it and adds PDF; Group 2 adds PNG + extra type).
- M2: PPM nonce = the file bytes of the last chunk when there are 36..55 of them, so nonce + padding fit in ONE chunk
  (one `sha1_update` per attempt, ~2x faster); otherwise 40 bytes. The example PPM gets 42 bytes, 1 chunk.
- N1: one search program + a list of engines (file handling, output and benchmark written once).
- O1: start at counter 0 by default, `-s` to choose (reproducible; split work by giving different starts).
- P1: batches of 2^20, progress every 10 s, independent check before saving.

**Test:** `./sha1_search -z 24 examples/example_frame_001.ppm` → hit in < 1 s, `sha1sum` of the output ends in `000000`;
full 32-bit run: see Results.

**Commit:** `Add scalar engine, PPM front-end and sha1_search program`

### Step 6: correctness tests

**What:** one program, `search_tests`, that checks the whole common part in about half a second and automatically
tests every engine added to `aad_engines.h`. It replaces `test_midstate.c` and `test_nonce.c`.

**How (6 sections, 27 checks):**
1. `sha1_buffer()` = the real `sha1sum` program, for 27 sizes (all padding edges: 55/56, 63/64/65, 119/120, ...,
   up to 100001 bytes; fixed-seed pseudo-random data, so every run is identical) and for the 6 example files.
2. Midstate + tail = full SHA1 for every nonce position in the last 300 bytes of every example file;
   positions needing more than 4 tail chunks are rejected.
3. Byte helpers and `hit_mask()`.
4. Teacher's examples: PDF template + `004051364713` = `f04350e8...00000000`; the scalar engine finds exactly that counter;
   `apply_counter()` rebuilds the final PDF byte by byte; PDF odometer carries/wrap-around; PNG `tEXt` CRC recomputed exactly.
5. PPM front-end: the example gets a 42-bit nonce in 1 tail chunk; a 4x4 image (59 bytes) gets 40 bits in 2 chunks;
   a PDF, a P5 file and a truncated P6 are rejected.
6. Engines: scalar searches 2^21 counters with 16 zero bits on a 1-chunk and a 2-chunk PPM (~32 hits each);
   every hit is verified with a full SHA1 of the modified file; **every other engine must return exactly the same hits**.

**Decisions:**
- Q1: one test program (one command, one "ALL ... PASSED").
- R1: new engines are compared with scalar on the same counters (catches missed hits, not only wrong ones).
  Checked on purpose: a fake engine that skips 1 counter in 4 (like a broken SIMD lane) fails both engine checks.
- S1: compare with the real `sha1sum` program (independent proof, not just self-consistency).
- T1: all edge cases above.
- `.gitignore`: compiled programs (`sha1_file`, `sha1_search`, `search_tests`, `test_midstate`, `test_nonce`) are no longer committed.

**Test:** `./search_tests` → `ALL 27 CHECKS PASSED`.

**Commit:** `Add search_tests: one test program for SHA1, midstate, nonce and all engines`

### Step 7: benchmark harness

**What:** measure attempts/min the same way for every engine, so scalar, SIMD and CUDA numbers are comparable.

**How (`aad_bench.h`, used by `sha1_search -B`):**
- Protocol: 1 s warm-up (not counted), then `-r` runs of `-B` seconds each; each run calls the engine on batches
  until the time is up and counts the attempts; the **median** attempts/min is reported. Counters never repeat across runs.
- Time: `CLOCK_MONOTONIC` (never jumps, unlike the time of day).
- Energy: RAPL counters `/sys/class/powercap/intel-rapl:N/energy_uj` read before and after each run (all CPU packages,
  handles the counter wrapping around) → watts and attempts/J; `NA` when not readable. This measures the whole CPU package,
  not only this program.
- Machine: CPU model from `/proc/cpuinfo` + number of cores, plus a user label (`-m thinkpad`).
- CSV (`-c FILE`): one line per run, header written when the file is new:
  `date,label,machine,engine,file,tail_chunks,zero_bits,seconds,attempts,attempts_per_min,hits,energy_J,attempts_per_J`.
- Also prints the expected time per hit: 2^zero_bits / attempts per second.

**Decisions:**
- U1: benchmark mode inside `sha1_search` (same engines, front-ends and options; new engines need no extra code).
- V1: fixed time + warm-up + median of repeats (a fixed number of attempts would last only a fraction of a second on a GPU).
- X1: screen + optional CSV (all runs from both of us in one table, ready for the report).
- Y1: RAPL energy when readable, `NA` otherwise (GPU energy: Group 2, e.g. `nvidia-smi`).
- Z1: automatic CPU name + `-m` label.

**Test:** `./sha1_search -B 5 -r 3 -m cloud-vm -c /tmp/r.csv examples/example_frame_001.ppm`: 3 runs within 1 % of each other,
3 CSV lines; search mode and `search_tests` unchanged (`ALL 27 CHECKS PASSED`).
Energy: tested on the ThinkPad (i7-8565U) after `sudo chmod a+r .../energy_uj`: ~39 W, 2.86e5 attempts/J.

**For the report:** `./sha1_search -B 60 -r 3 -m LABEL -c results.csv FILE` for each engine and machine.

**Commit:** `Add benchmark mode with median attempts/min, CSV output and RAPL energy`

### Step 8: build setup

**What:** build, test and benchmark with `make`, and let new engines be added without new compile commands.

**How (added to the teacher's `makefile`, nothing of his removed):**
- `make` (or `make all`) builds `sha1_search`, `search_tests`, `sha1_file`. The `all` target is placed first because
  `make` runs the first target: before, the first one was `clean`, so a plain `make` deleted programs instead of building.
- `make test` builds and runs `search_tests`.
- `make bench LABEL=thinkpad [ENGINE=scalar] [BENCH_FILE=...]` runs the report benchmark (3 x 60 s) into `results.csv`;
  `LABEL` defaults to the computer's host name.
- `make clean` also removes our programs (and the old `test_midstate`/`test_nonce`).
- `SEARCH_CFLAGS` holds the teacher's strict flags once; an engine needing more (e.g. `-fopenmp`) adds them there.
- `SEARCH_HEADERS` lists every header our programs include, so editing any header rebuilds what depends on it.

**Decisions:**
- AA1: one makefile (the teacher's, extended). My tools cannot write `makefile`, so it was delivered as `makefile.new`
  and moved into place by hand (`mv makefile.new makefile`), which also keeps the tab characters `make` needs.
- AB1: build + `test` + `bench` + `clean` targets. AC1: header dependencies. AD1: one `SEARCH_CFLAGS` variable.

**Test:** `make` builds the 3 programs; `make test` → `ALL 27 CHECKS PASSED`; touching `aad_search.h` rebuilds exactly the
2 programs that use it; a second `make` does nothing; `make clean` removes them; the teacher's `sha1_cpu_tests` and
`parse_png` targets still work.

**Commit:** `Add makefile targets for search programs, tests and benchmark`

### How to build

```bash
make            # build sha1_search, search_tests, sha1_file
make test       # run the 27 correctness checks
make bench LABEL=thinkpad              # 3 x 60 s scalar benchmark -> results.csv
./sha1_search examples/example_frame_001.ppm   # a real 32-bit search
```

---

## Group 1: CPU SIMD line

| Task | Type | Status | Who | Notes |
|---|---|---|---|---|
| PDF front-end | mandatory | ✅ | Guilherme | `prepare_pdf()` in `aad_formats.h`; 32-bit hit, `pdfinfo` OK |
| PPM front-end | mandatory | ✅ | Rafael | `prepare_ppm()` in `aad_formats.h` (LSB nonce, 1-chunk sizing); 32-bit hit read by the teacher's `aad_ppm.h` |
| SIMD engine AVX / NEON | mandatory | ✅ AVX · ✅ NEON (run and tested on an Apple M5, 2026-11-22) | Guilherme | `aad_engine_simd.h`; avx 1.47x scalar on PPM (i7-12700H, 3 x 10 s, 2026-11-24); neon 1.77x scalar (Apple M5, 5 s runs) |
| SIMD engine AVX2 / AVX-512 | optional | 🔄 AVX2 ✅ · AVX-512 needs a machine with it (i7-12700H has no `avx512f`) | Guilherme | same macro; avx2 2.51x scalar on PPM (3 x 10 s) |
| OpenMP | recommended | ✅ engine, scaling curve with energy (2026-11-24) | Guilherme | `aad_engine_openmp.h`; 20 threads = 5.4x one thread, 14.6x scalar, 8.5x scalar attempts/J |
| Server + clients | recommended | 🔄 works with 2 clients, all 4 formats, macOS + Linux clients (container on the M5); test with a second real machine to do | Rafael | `sha1_server.c`, `sha1_client.c`, `aad_net.h`; 2 clients = 96..99 % of their summed speed |
| Other framework | optional | ✅ Metal on the Apple M5 GPU (`make METAL=1`, engine `metal`) | Rafael | `aad_search_metal_kernel.metal`, `aad_engine_metal.m`; 32-bit hits on all 4 formats; 8.5..9.2e10 attempts/min = ~14x `omp` (10 CPU cores) on the same chip |
| Energy: CPU | recommended | ✅ | Rafael + Guilherme | RAPL: scalar on ThinkPad; all 5 CPU engines x 4 formats on the i7-12700H (2026-11-24) |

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
- Still to do: a second real machine (Guilherme's PC, or Dinis's RTX 4090 with a `cuda` client).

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

## Group 2: GPU line

| Task | Type | Status | Who | Notes |
|---|---|---|---|---|
| PNG front-end | mandatory | ✅ `prepare_png` (branch `png-frontend`) | Group 2 | `counter` tEXt chunk before IEND, 12 decimal digits + leading-'0' filler putting the digits at byte 27 of the tail chunk, the latest for 1 chunk, so the CUDA fast kernel precomputes more rounds (PNA), existing chunk reused (PNB); `job_enable_crc()` now precomputes the CRC up to the first nonce byte; J2: CRC linear, so CRC = const ^ one table entry per digit (`crc_digit[]` in the job, built once); J3: `next_nonce` XORs out the old / in the new entry of the changed digits only (usually 2 lookups). PNG speed before → after (Ultra 7 255H, 3 x 5 s): scalar 4.36e8 → 5.76e8, avx2 9.14e8 → 1.38e9, omp 1.03e10 → 1.45e10 attempts/min (PPM without CRC: 6.34e8, 1.58e9, 1.64e10); tests 5c (reproduces the teacher's final PNG byte by byte, tables = byte-by-byte CRC) |
| Extra file type front-end | mandatory | ✅ GZIP, `prepare_gzip` (branch `png-frontend`) | André | `.gz`/`.tgz`: an EMPTY member appended (RFC 1952 allows several), its header comment = 12 decimal digits; `zcat` output unchanged and no CRC to update (CRC of no data = 0); leading-'0' filler putting the digits at byte 32 of the tail chunk, the latest for 1 chunk (GZA); our member reused if already there (GZB); MTIME 0, OS 255, empty deflate `03 00`; only magic bytes checked, tests 5d run `gzip -t` + `zcat`/`cmp` (GZC); note: `gzip -l` reads only the last member, so it shows CRC 0 and size 0 |
| CUDA engine | mandatory | ✅ all 4 formats on fast kernels (RTX 4090: PPM 2.50e12, PDF 2.44e12, PNG 2.21e12, GZIP 2.35e12 attempts/min) | Dinis | `aad_engine_cuda.h`, `aad_search_cuda_kernel.cu`; registered as `cuda` with `make CUDA=1`; same hits as scalar in `search_tests`; details below |
| CUDA tuning | recommended | ✅ `cuda_tune`, `make cuda_blocks`, `make cuda_variants`; v1 → final +40 % on the PPM | Dinis | 512 counters/thread, batch 2^30, 128 threads/block; ncu: integer ALU 96 % busy, 557 instructions per attempt (PPM) |
| MPI | recommended | ⬜ | | |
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

## Unassigned

| Task | Status |
|---|---|
| Phones | ⬜ |
| Raspberry Pi | ⬜ |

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

## Ideas (from `WORK_PLAN.md`, not committed)

Self-referential files, harder searches (36+ bits, vanity endings), live dashboard, media (movie, WAV), compiler comparison.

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

cloud-vm: 5 s test runs. thinkpad: report-quality runs (`-B 60 -r 3`, raw data in `results.csv`); runs within 0.4 % of each other;
≈ 6.4 min and ≈ 15 kJ per 32-bit hit; power is the whole CPU package (other cores, integrated GPU), not only this program;
one run found a real 32-bit hit by chance. Laptop power profile not recorded (Balanced vs Performance may change the result).
