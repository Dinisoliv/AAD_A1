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
| Common part | 3 of 6 tasks (File I/O core, engine interface, scalar engine) | 1 (tests) | 2 | Rafael |
| Group 1: CPU SIMD line | 0 of 8 | 0 | 8 | Rafael (some) + colleague |
| Group 2: GPU line | 0 of 8 | 0 | 8 | (to define) |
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

---

## Common part

| Task (`WORK_PLAN.md`) | Status | Step | Files |
|---|---|---|---|
| File I/O core | ✅ read file, SHA1 + padding, midstate + tail, `apply_counter`, `save_file` | 2, 3, 4, 5 | `aad_file_core.h`, `sha1_file.c`, `test_midstate.c` |
| Engine interface + `write_nonce` | ✅ (to confirm with Dinis: GPU uses it) | 4 | `aad_search.h`, `test_nonce.c` |
| Scalar engine | ✅ | 5 | `aad_engine_scalar.h`, `aad_engines.h`, `aad_formats.h`, `sha1_search.c` |
| Correctness tests | ⏳ next; per-step tests exist (`sha1_file`, `test_midstate`, `test_nonce`); shared test program in step 6 | 6 | |
| Benchmark harness | ⬜ | 7 | |
| Build setup | ⬜ (compile commands below for now) | 8 | |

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

**Test:** `./test_midstate FILE... 2>/dev/null`: for every nonce position in the last 300 bytes of each example file,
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

**Test:** `./test_nonce` (from AAD_A1): `hit_mask` values; teacher's PDF template + counter `004051364713` gives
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

### How to build (until step 8 adds makefile targets)

```bash
cc -march=native -Wall -Wextra -Wshadow -Werror -O3 sha1_file.c -o sha1_file
cc -march=native -Wall -Wextra -Wshadow -Werror -O3 test_midstate.c -o test_midstate
cc -march=native -Wall -Wextra -Wshadow -Werror -O3 test_nonce.c -o test_nonce
cc -march=native -Wall -Wextra -Wshadow -Werror -O3 sha1_search.c -o sha1_search
```

---

## Group 1: CPU SIMD line

| Task | Type | Status | Who | Notes |
|---|---|---|---|---|
| PDF front-end | mandatory | ⬜ | | add `prepare_pdf()` to `aad_formats.h` |
| PPM front-end | mandatory | 🔄 | Rafael | minimal version in `aad_formats.h` (LSB nonce, 1-chunk sizing); finds hits |
| SIMD engine AVX / NEON | mandatory | ⬜ | | |
| SIMD engine AVX2 / AVX-512 | optional | ⬜ | | |
| OpenMP | recommended | ⬜ | | |
| Server + clients | recommended | ⬜ | | |
| Other framework | optional | ⬜ | | |
| Energy: CPU | recommended | ⬜ | | |

## Group 2: GPU line

| Task | Type | Status | Who | Notes |
|---|---|---|---|---|
| PNG front-end | mandatory | ⬜ | | CRC already supported by the job: use `job_enable_crc()` |
| Extra file type front-end | mandatory | ⬜ | | type TBD |
| CUDA engine | mandatory | ⬜ | | uses `search_job_t`; helpers are `__host__ __device__`; needs a `__constant__` CRC table for PNG |
| CUDA tuning | recommended | ⬜ | | |
| MPI | recommended | ⬜ | | |
| WebAssembly ± SIMD | recommended / optional | ⬜ | | |
| SHA hardware instructions | optional | ⬜ | | |
| Energy: GPU | recommended | ⬜ | | |

## Unassigned

| Task | Status |
|---|---|
| Phones | ⬜ |
| Raspberry Pi | ⬜ |

## Ideas (from `WORK_PLAN.md`, not committed)

Self-referential files, harder searches (36+ bits, vanity endings), live dashboard, media (movie, WAV), compiler comparison.

## Results

Search runs (not yet the fixed-time benchmark of step 7):

| Date | Machine | Engine | File | Bits | Attempts | Time | Attempts/min | Result |
|---|---|---|---|---|---|---|---|---|
| 2026-11-14 | Intel Xeon @ 2.10 GHz (cloud VM, 1 core) | scalar | `example_frame_001.ppm` (1 tail chunk) | 32 | 1,150,101,452 | 96.3 s | 7.2e8 | hit, counter 1150101451, SHA1 `c8577147ed9038976bfa23b9fba717f600000000` |

Reproduce instantly: `./sha1_search -s 1150101451 examples/example_frame_001.ppm`.
Expected time per 32-bit hit at this speed: 2^32 / (7.2e8 / 60) ≈ 6 minutes (this run was lucky).
