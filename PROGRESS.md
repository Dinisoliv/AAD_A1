# AAD_A1: progress log (common part)

Goal: change a few bytes near the end of a file so that its SHA1 ends in 32 zero bits (`...00000000`),
then do the same search with many engines (scalar, SIMD, CUDA, ...) and measure attempts/min.

AI use: code written with Claude (AI assistant) in a co-working way: we decide together, Claude writes
and explains, we review and test every step.

## Status

| Step | Common-part task | Status | Files |
|---|---|---|---|
| 1 | Understand the problem | done | (no code) |
| 2 | File I/O core: full-file SHA1 | done | `aad_file_core.h`, `sha1_file.c` |
| 3 | File I/O core: midstate + tail | done | `aad_search.h`, `aad_file_core.h`, `test_midstate.c` |
| 4 | Engine interface + `write_nonce` | next | |
| 5 | Scalar engine (finds a hit on a PPM) | todo | |
| 6 | Correctness tests | todo | |
| 7 | Benchmark harness (attempts/min, energy) | todo | |
| 8 | Build setup (makefile targets) | todo | |

---

## Step 1: understand the problem

- SHA1 cannot be reversed, so we **brute-force** it: change a small field (the **nonce**), hash, check, repeat.
  Each attempt has a 1 in 2^32 chance, so we expect ~4.3 billion attempts per file.
- SHA1 processes the file in **64-byte chunks**, updating a 5-word state (`sha1_update()` does one chunk).
- 32 trailing zero bits means the last 8 hex digits are 0, i.e. **`hash[4] == 0`**.
- Where the nonce goes: PDF (comment before `startxref`), PNG (`tEXt` chunk + CRC), PPM (pixel LSBs).

## Step 2: full-file SHA1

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

## Step 3: midstate + tail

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

## How to build (until step 8 adds makefile targets)

```bash
cc -march=native -Wall -Wextra -Wshadow -Werror -O3 sha1_file.c -o sha1_file
cc -march=native -Wall -Wextra -Wshadow -Werror -O3 test_midstate.c -o test_midstate
```
