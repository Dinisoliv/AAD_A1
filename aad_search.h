//
// AAD_A1 --- common part: the search job = the ENGINE INTERFACE (what every engine receives)
//
// step 3: midstate + tail
//
//   file:  [chunk 0][chunk 1] ... [chunk K-1] | [chunk K ... end of file + SHA1 padding]
//           └── hashed ONCE -> midstate[5] ──┘   └── the tail: re-hashed on every attempt ──┘
//
// chunk K is the chunk that contains the first nonce byte
//
// step 4: the nonce, the hit condition and the engine signature
//
//   counter -> nonce bytes (G1, "digits in base radix"):
//     nonce byte i = nonce_base[i] + digit i of the counter in base radix (least significant digit in the LAST byte)
//       PDF:  radix 10, nonce_base[i] = '0'           -> decimal digits, e.g. "004051364713"
//       PPM:  radix  2, nonce_base[i] = byte & 0xFE   -> only the least significant bit of each byte changes
//       PNG:  e.g. radix 64, nonce_base[i] = '0'      -> printable text, plus the chunk CRC (J1, see crc_*)
//   write_nonce(counter) writes all the digits (uses divisions: once at the start, or once per GPU thread)
//   next_nonce()         adds 1 like an odometer (H2: no divisions, usually only one byte changes)
//
//   engine (I1): search the counters first, first+1, ..., first+count-1
//                store up to max_hits winning counters in hits[] and return the TOTAL number of hits
//                (splitting work = giving different ranges to threads, GPU blocks, MPI ranks, clients, ...)
//
//   hit (K1): the low zero_bits bits of hash[4] are zero (32 for the assignment, fewer for quick tests)
//
// decisions: D2 (tail as big-endian words), E1 (at most MAX_TAIL_CHUNKS chunks, no malloc),
//            G1, H2, I1, J1, K1 (see above), and every helper compiles both on the CPU and in CUDA (AAD_HD)
//
// requires: aad_data_types.h (on the CPU it includes aad_png_crc.h itself, for the CRC table)
//

#ifndef AAD_SEARCH
#define AAD_SEARCH

#ifdef __CUDACC__
# define AAD_HD __host__ __device__ static inline // usable in CPU code AND inside CUDA kernels
#else
# define AAD_HD static inline
// CRC table for PNG (J1); compute_png_crc() may be unused, so silence that warning for this header only
# pragma GCC diagnostic push
# pragma GCC diagnostic ignored "-Wunused-function"
# include "aad_png_crc.h"
# pragma GCC diagnostic pop
#endif

#define MAX_TAIL_CHUNKS 4  // 4 * 64 = 256 bytes: nonce + rest of the file + padding must fit here
#define MAX_NONCE_LEN  64  // at most 64 nonce bytes (digits)
#define CUDA_MAX_HITS 256  // hits stored per CUDA kernel launch (the teacher's cuda_data_t allows only 4 kernel arguments)
#define MAX_CRC_DIGIT_TABLE 256 // J2: per-digit CRC tables only if nonce_len * radix <= 256 (PNG: 12 * 10 = 120)

typedef struct
{
  // step 3: midstate + tail
  u32_t midstate[5];                 // SHA1 state after all the chunks that never change
  u32_t tail[MAX_TAIL_CHUNKS * 16];  // the chunks that may change, as big-endian SHA1 words (padding included)
  int n_tail_chunks;                 // how many of the MAX_TAIL_CHUNKS chunks are used
  long tail_file_offset;             // file offset of the first tail byte (always a multiple of 64)
  int tail_file_size;                // how many tail bytes are file bytes (the rest is SHA1 padding)
  // step 4: the nonce (G1)
  int nonce_pos;                     // tail offset of the first nonce byte
  int nonce_len;                     // number of nonce bytes = number of digits
  int radix;                         // 2..256
  u08_t nonce_base[MAX_NONCE_LEN];   // nonce byte i = nonce_base[i] + digit i
  // step 4: what counts as a hit (K1)
  int zero_bits;                     // 1..32 trailing zero bits of the SHA1 hash
  // step 4: optional PNG chunk CRC, recomputed after every nonce change (J1); crc_pos < 0 means "no CRC"
  int crc_pos;                       // tail offset of the 4 CRC bytes (big-endian)
  int crc_from;                      // tail offset where the CRC computation continues
  u32_t crc_init;                    // raw CRC register value at crc_from (covers any CRC bytes before the tail)
  // Group 2: per-digit CRC tables (J2, see update_tail_crc()); crc_fast == 0 means "use the byte-by-byte loop"
  int crc_fast;                      // 1 if crc_digit[] is valid
  u32_t crc_const;                   // final CRC when every nonce byte is 0 (constant bytes + crc_init + final xor)
  u32_t crc_digit[MAX_CRC_DIGIT_TABLE]; // crc_digit[i * radix + d] = what digit d at nonce byte i XORs into the CRC
}
search_job_t;


//
// the engine signature (I1) --- scalar, avx, avx2, neon, openmp, the cuda host wrapper, ... all look like this
//

typedef int (*search_engine_t)(const search_job_t *job,u64_t first,u64_t count,u64_t *hits,int max_hits);


//
// byte access inside the tail
//
// tail byte pos is inside word pos / 4; in a big-endian word the first byte (pos % 4 == 0) is the top 8 bits:
//   pos % 4:   0        1        2        3
//   bits:    31..24   23..16   15..8     7..0      ->  shift = 8 * (3 - pos % 4)
// (pos >> 2 is pos / 4 and pos & 3 is pos % 4, written with bit operations because they are cheaper)
//

AAD_HD void tail_set_byte(u32_t *tail,int pos,u32_t value)
{
  int shift = 8 * (3 - (pos & 3));
  tail[pos >> 2] = (tail[pos >> 2] & ~(0xFFu << shift)) // clear the 8 bits of that byte...
                 | ((value & 0xFFu) << shift);          // ...and put the new value there
}

AAD_HD u32_t tail_get_byte(const u32_t *tail,int pos)
{
  return (tail[pos >> 2] >> (8 * (3 - (pos & 3)))) & 0xFFu;
}


//
// hit test (K1): (hash[4] & hit_mask(zero_bits)) == 0
//

AAD_HD u32_t hit_mask(int zero_bits)
{
  return (zero_bits >= 32) ? 0xFFFFFFFFu : ((1u << zero_bits) - 1u); // (1u << 32) is undefined in C, hence the special case
}


//
// update_tail_crc() (J1): recompute the PNG chunk CRC after the nonce changed (does nothing if crc_pos < 0)
//
// CUDA code must define AAD_CRC_TABLE as the name of a __constant__ copy of png_crc_table[] before including this file
//

#ifndef AAD_CRC_TABLE
# define AAD_CRC_TABLE png_crc_table
#endif

//
// J2 (Group 2): the CRC is linear over GF(2) (XOR), so with everything else fixed
//   CRC(nonce) = crc_const ^ crc_digit[digit 0] ^ crc_digit[digit 1] ^ ... ^ crc_digit[digit nonce_len-1]
// one table lookup per digit, all independent (no chain of dependent steps like the byte-by-byte loop);
// the tables are built by job_prepare_crc_digits() (aad_file_core.h); otherwise the byte-by-byte loop is used
//

AAD_HD void update_tail_crc(const search_job_t *job,u32_t *tail)
{
  u32_t crc;

  if(job->crc_pos < 0)
    return;
  if(job->crc_fast)
  {
    crc = job->crc_const;
    for(int i = 0;i < job->nonce_len;i++)
      crc ^= job->crc_digit[i * job->radix + (int)(tail_get_byte(tail,job->nonce_pos + i) - job->nonce_base[i])];
  }
  else
  {
    crc = job->crc_init;
    for(int p = job->crc_from;p < job->crc_pos;p++)
      crc = AAD_CRC_TABLE[(crc ^ tail_get_byte(tail,p)) & 0xFFu] ^ (crc >> 8); // same formula as update_png_crc()
    crc ^= 0xFFFFFFFFu;                                                       // final step of compute_png_crc()
  }
  tail_set_byte(tail,job->crc_pos + 0,crc >> 24);
  tail_set_byte(tail,job->crc_pos + 1,crc >> 16);
  tail_set_byte(tail,job->crc_pos + 2,crc >>  8);
  tail_set_byte(tail,job->crc_pos + 3,crc      );
}


//
// write_nonce() (G1): write all the digits of counter into the nonce bytes (+ fix the CRC)
//
// last digit first: digit = counter % radix, then counter /= radix, moving towards the first nonce byte
//

AAD_HD void write_nonce(const search_job_t *job,u32_t *tail,u64_t counter)
{
  u64_t radix = (u64_t)job->radix;
  for(int i = job->nonce_len - 1;i >= 0;i--)
  {
    tail_set_byte(tail,job->nonce_pos + i,(u32_t)job->nonce_base[i] + (u32_t)(counter % radix));
    counter /= radix;
  }
  update_tail_crc(job,tail);
}


//
// next_nonce() (H2): counter + 1, like an odometer
//
// add 1 to the last digit; if it reaches radix it becomes 0 and the carry moves to the previous digit
// (when every digit was radix-1 all of them become 0: the counter wraps around)
//
// J3 (Group 2): with the per-digit CRC tables only the digits that changed touch the CRC:
//   new CRC = old CRC ^ crc_digit[old digit] ^ crc_digit[new digit], for each changed digit (usually just the last one)
//

AAD_HD void next_nonce(const search_job_t *job,u32_t *tail)
{
  u32_t delta = 0u; // J3: XOR of the CRC changes
  for(int i = job->nonce_len - 1;i >= 0;i--)
  {
    int pos = job->nonce_pos + i;
    u32_t digit = tail_get_byte(tail,pos) - (u32_t)job->nonce_base[i] + 1u;
    if(digit < (u32_t)job->radix)
    {
      tail_set_byte(tail,pos,(u32_t)job->nonce_base[i] + digit);
      if(job->crc_fast)
        delta ^= job->crc_digit[i * job->radix + (int)digit - 1] ^ job->crc_digit[i * job->radix + (int)digit];
      break;                                              // no carry: done
    }
    tail_set_byte(tail,pos,(u32_t)job->nonce_base[i]);    // this digit wraps to 0, carry to the previous one
    if(job->crc_fast)
      delta ^= job->crc_digit[i * job->radix + job->radix - 1] ^ job->crc_digit[i * job->radix];
  }
  if(job->crc_pos < 0)
    return;
  if(!job->crc_fast)
  {
    update_tail_crc(job,tail);
    return;
  }
  for(int k = 0;k < 4;k++) // the CRC is stored big-endian: byte k holds bits 31-8k..24-8k
    tail_set_byte(tail,job->crc_pos + k,tail_get_byte(tail,job->crc_pos + k) ^ (delta >> (24 - 8 * k)));
}

#endif
