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
| Group 1: CPU SIMD line | 3 of 8 | 3 | 2 | Rafael + Guilherme |
| Group 2: GPU line | 2 of 8 (PNG front-end, GZIP extra file type: branch `png-frontend`) | 3 (CUDA engine, tuning, GPU energy: on branch `cuda-engine`, not merged) | 3 | Dinis + André |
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

---

## Common part

| Task (`WORK_PLAN.md`) | Status | Step | Files |
|---|---|---|---|
| File I/O core | ✅ read file, SHA1 + padding, midstate + tail, `apply_counter`, `save_file` | 2, 3, 4, 5 | `aad_file_core.h`, `sha1_file.c` |
| Engine interface + `write_nonce` | ✅ (to confirm with Dinis: GPU uses it) | 4 | `aad_search.h` |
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
| SIMD engine AVX / NEON | mandatory | ✅ AVX · ✅ NEON (run and tested on an Apple M5, 2026-11-22) | Guilherme | `aad_engine_simd.h`; avx 1.53x scalar (i7-12700H, 5 s runs); neon 1.77x scalar (Apple M5, 5 s runs) |
| SIMD engine AVX2 / AVX-512 | optional | 🔄 AVX2 ✅ · AVX-512 needs a machine with it | Guilherme | same macro; avx2 2.58x scalar |
| OpenMP | recommended | 🔄 engine ✅, quick scaling curve ✅, report runs with energy to do | Guilherme | `aad_engine_openmp.h`; 20 threads = 5.8x one thread, 14x scalar |
| Server + clients | recommended | ⬜ | | |
| Other framework | optional | ⬜ | | |
| Energy: CPU | recommended | 🔄 | Rafael | RAPL measurement in the harness works (scalar on ThinkPad); other CPU engines to measure |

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
Not tested yet: the `libomp` path (not installed on the M5).

**Test:** `ALL 39 CHECKS PASSED` (scalar + neon: neon = scalar on the 1-chunk PPM, the 2-chunk PPM and the PDF, also on the
awkward range of 1000003 counters from 777). `./sha1_search -e neon -z 24 examples/example_frame_001.ppm` → counter 5302264
(same as avx/avx2), `shasum` = `f42c909823b51f6e62e662dd404badee9d000000`.

**Speed (Apple M5, `-B 5 -r 3`, quick runs, power mode not recorded):** scalar 6.93e6/s, neon 1.23e7/s (**1.77x**).
The benchmark prints `unknown CPU` (no `/proc/cpuinfo` on macOS) and energy `NA` (no RAPL; macOS would need `powermetrics`).

## Group 2: GPU line

| Task | Type | Status | Who | Notes |
|---|---|---|---|---|
| PNG front-end | mandatory | ✅ `prepare_png` (branch `png-frontend`) | Group 2 | `counter` tEXt chunk before IEND, 12 decimal digits + leading-'0' filler for 1 tail chunk (PNA), existing chunk reused (PNB); `job_enable_crc()` now precomputes the CRC up to the first nonce byte; J2: CRC linear, so CRC = const ^ one table entry per digit (`crc_digit[]` in the job, built once); J3: `next_nonce` XORs out the old / in the new entry of the changed digits only (usually 2 lookups). PNG speed before → after (Ultra 7 255H, 3 x 5 s): scalar 4.36e8 → 5.76e8, avx2 9.14e8 → 1.38e9, omp 1.03e10 → 1.45e10 attempts/min (PPM without CRC: 6.34e8, 1.58e9, 1.64e10); tests 5c (reproduces the teacher's final PNG byte by byte, tables = byte-by-byte CRC) |
| Extra file type front-end | mandatory | ✅ GZIP, `prepare_gzip` (branch `png-frontend`) | André | `.gz`/`.tgz`: an EMPTY member appended (RFC 1952 allows several), its header comment = 12 decimal digits; `zcat` output unchanged and no CRC to update (CRC of no data = 0); leading-'0' filler for 1 tail chunk (GZA); our member reused if already there (GZB); MTIME 0, OS 255, empty deflate `03 00`; only magic bytes checked, tests 5d run `gzip -t` + `zcat`/`cmp` (GZC); note: `gzip -l` reads only the last member, so it shows CRC 0 and size 0 |
| CUDA engine | mandatory | 🔄 written on branch `cuda-engine` (not merged into `main`) | Dinis | uses `search_job_t`; helpers are `__host__ __device__`; needs a `__constant__` CRC table for PNG · `aad_engine_cuda.h`, `aad_search_cuda_kernel.cu`; registered as `cuda` with `make CUDA=1` |
| CUDA tuning | recommended | 🔄 on branch `cuda-engine`: `cuda_tune` sweep, defaults for RTX 4090, fast 1-chunk kernel | Dinis | best config: 512 counters/thread, batch 2^30; attempts/min not yet recorded here |
| MPI | recommended | ⬜ | | |
| WebAssembly ± SIMD | recommended / optional | ⬜ | | |
| SHA hardware instructions | optional | ⬜ | | |
| Energy: GPU | recommended | 🔄 NVML in `aad_bench.h` on branch `cuda-engine` | Dinis | GPU watts via NVML (`dlopen`, `NA` without NVIDIA); CPU+GPU attempts/J; 3 new CSV columns |

### Group 2: CUDA engine (branch `cuda-engine`, Dinis, not merged yet)

Summary from the branch's commits (8 commits, 2026-11-21..22); not built or run in this check (no NVIDIA GPU here).

- **Step 0:** teacher's `sha1_cuda_test` builds with CUDA 13 (`cuCtxCreate` extra argument, guarded by `CUDA_VERSION`);
  `CUDA_ARCH ?= sm_75` can be overridden per machine (e.g. `sm_89` for the RTX 4090).
- **Step 1 (`cuda_step1`):** one attempt per thread; the job lives in `__constant__` memory (`c_job`, copied with
  `cuModuleGetGlobal`); GPU hashes of 2^16 counters = `job_hash()` on the CPU.
- **Step 2 (`cuda_step2`):** each thread searches `per_thread` consecutive counters (`write_nonce` once, then the odometer);
  hits via `atomicAdd` into the storage area; hits = scalar at 16 bits; speed run on 2^34 counters at 32 bits with every hit
  checked by a full SHA1. Fix: the teacher's `cuda_data_t` allows only 4 kernel arguments, so the hit limit is
  `CUDA_MAX_HITS` (256) in `aad_search.h`.
- **Step 3 (`search_cuda`, `aad_engine_cuda.h`):** follows the engine interface (lazy CUDA init, job copied only when it
  changes); `make CUDA=1` registers `cuda` in `aad_engines.h`, so `sha1_search`, `search_tests` and the benchmark use it.
- **Step 4 (tuning):** `cuda_tune [FILE] [SECONDS] [CSV]` sweeps per_thread x batch; RTX 4090: 512 counters/thread, batch 2^30
  (128..4096 within 2 %, 64 is −3 %); `make cuda_resources` shows registers/spills. NVML GPU energy added to the benchmark.
- **Step 5 (fast kernel):** for 1 tail chunk without CRC: rounds before the first nonce word computed once per thread,
  rounds 76..79 skipped (`hash[4] = midstate[4] + ROTATE(a_76,30)`), one kernel per first-nonce word (`search_cuda_fast_k0..15`);
  multi-chunk and PNG jobs keep the generic kernel. Checked on the CPU (kernel source as C++): 2000 random jobs, same hits as scalar.

**Still to do:** merge into `main`; record RTX 4090 attempts/min and energy in Results / `results.csv`; 32-bit hits on all
formats (PNG front-end and extra file type not written yet).

## Unassigned

| Task | Status |
|---|---|
| Phones | ⬜ |
| Raspberry Pi | ⬜ |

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

| 2026-11-23 | Apple M5 (10 cores) | neon | `example_frame_001.ppm` (1 tail chunk) | 32 | 1,150,101,452 | 79.6 s | 8.7e8 | hit, counter 1150101451, SHA1 `c8577147ed9038976bfa23b9fba717f600000000` (= scalar's) |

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

cloud-vm: 5 s test runs. thinkpad: report-quality runs (`-B 60 -r 3`, raw data in `results.csv`); runs within 0.4 % of each other;
≈ 6.4 min and ≈ 15 kJ per 32-bit hit; power is the whole CPU package (other cores, integrated GPU), not only this program;
one run found a real 32-bit hit by chance. Laptop power profile not recorded (Balanced vs Performance may change the result).
