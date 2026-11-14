//
// AAD_A1 --- common part: the search job (what every engine receives)
//
// step 3: midstate + tail
//
//   file:  [chunk 0][chunk 1] ... [chunk K-1] | [chunk K ... end of file + SHA1 padding]
//           └── hashed ONCE -> midstate[5] ──┘   └── the tail: re-hashed on every attempt ──┘
//
// chunk K is the chunk that contains the first nonce byte
//
// decisions:
//   D2 --- the tail is stored as big-endian 32-bit words, ready for sha1_update() (no conversion per attempt);
//          single bytes are changed with tail_set_byte() / tail_get_byte()
//   E1 --- the tail has a fixed maximum size of MAX_TAIL_CHUNKS chunks, stored inside the struct (no malloc)
//
// requires: aad_data_types.h
//

#ifndef AAD_SEARCH
#define AAD_SEARCH

#define MAX_TAIL_CHUNKS 4 // 4 * 64 = 256 bytes: nonce + rest of the file + padding must fit here

typedef struct
{
  u32_t midstate[5];                 // SHA1 state after all the chunks that never change
  u32_t tail[MAX_TAIL_CHUNKS * 16];  // the chunks that may change, as big-endian SHA1 words (padding included)
  int n_tail_chunks;                 // how many of the MAX_TAIL_CHUNKS chunks are used
  long tail_file_offset;             // file offset of the first tail byte (always a multiple of 64)
  int tail_file_size;                // how many tail bytes are file bytes (the rest is SHA1 padding)
  // step 4 will add here: where the nonce is and how a counter becomes nonce bytes
}
search_job_t;


//
// byte access inside the tail
//
// tail byte pos is inside word pos / 4; in a big-endian word the first byte (pos % 4 == 0) is the top 8 bits:
//   pos % 4:   0        1        2        3
//   bits:    31..24   23..16   15..8     7..0      ->  shift = 8 * (3 - pos % 4)
// (pos >> 2 is pos / 4 and pos & 3 is pos % 4, written with bit operations because they are cheaper)
//

static inline void tail_set_byte(u32_t *tail,int pos,u32_t value)
{
  int shift = 8 * (3 - (pos & 3));
  tail[pos >> 2] = (tail[pos >> 2] & ~(0xFFu << shift)) // clear the 8 bits of that byte...
                 | ((value & 0xFFu) << shift);          // ...and put the new value there
}

static inline u32_t tail_get_byte(const u32_t *tail,int pos)
{
  return (tail[pos >> 2] >> (8 * (3 - (pos & 3)))) & 0xFFu;
}

#endif
