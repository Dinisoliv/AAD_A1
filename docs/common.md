# AAD_A1: common part, step details

Moved from `PROGRESS.md` on 2026-11-25, text unchanged; the short status is in [PROGRESS.md](../PROGRESS.md).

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

**Added 2026-11-25 (decision ST):** for 4 of the hits that scalar finds on each test file, every engine also searches a
range of 10007 counters that STARTS exactly at the hit and one that ENDS exactly at it, and must find the hit both times.
Before, an engine that skips the first counter of every GPU thread was caught only when a hit happened to fall there (once,
by luck; on a later run not at all); now a Metal kernel that skips the first or the last counter of every thread fails
the new check on all 5 files, every time. `make test` (macOS, `METAL=1`): `ALL 124 CHECKS PASSED`.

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
