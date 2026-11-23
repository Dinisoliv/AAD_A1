//
// AAD_A1 --- common part: file I/O core (step 2: full SHA1 of a file)
//
// requires: <stdio.h>, <stdlib.h>, aad_data_types.h, aad_sha1_cpu.h
//

#ifndef AAD_FILE_CORE
#define AAD_FILE_CORE

#define FILE_EXTRA_BYTES 64 // room after the file data, for later changes (e.g. inserting a PDF comment)


//
// a whole file in memory
//

typedef struct
{
  u08_t *data; // the file bytes (allocated size: size + FILE_EXTRA_BYTES)
  long size;   // the file size in bytes
}
file_buf_t;


//
// load_file(): read a whole file into memory
//
// returns 0 on success, -1 on failure; on success, free(f->data) when done
//

__attribute__((unused))
static int load_file(const char *file_name,file_buf_t *f)
{
  FILE *fp;

  f->data = NULL;
  f->size = 0;
  fp = fopen(file_name,"rb");
  if(fp == NULL)
  {
    fprintf(stderr,"load_file(\"%s\"): unable to open the file\n",file_name);
    return -1;
  }
  // find the file size: jump to the end, ask the position, jump back
  if(fseek(fp,0L,SEEK_END) != 0 || (f->size = ftell(fp)) < 0 || fseek(fp,0L,SEEK_SET) != 0)
  {
    fprintf(stderr,"load_file(\"%s\"): unable to get the file size\n",file_name);
    fclose(fp);
    return -1;
  }
  // allocate and read everything in one go
  f->data = (u08_t *)malloc((size_t)f->size + FILE_EXTRA_BYTES);
  if(f->data == NULL)
  {
    fprintf(stderr,"load_file(\"%s\"): out of memory\n",file_name);
    fclose(fp);
    return -1;
  }
  if(fread(f->data,1,(size_t)f->size,fp) != (size_t)f->size)
  {
    fprintf(stderr,"load_file(\"%s\"): read error\n",file_name);
    free(f->data);
    f->data = NULL;
    fclose(fp);
    return -1;
  }
  fclose(fp);
  return 0;
}


//
// step 5: save_file() --- write the whole buffer to a file
//
// returns 0 on success, -1 on failure
//

__attribute__((unused))
static int save_file(const char *file_name,const file_buf_t *f)
{
  FILE *fp = fopen(file_name,"wb");

  if(fp == NULL)
  {
    fprintf(stderr,"save_file(\"%s\"): unable to create the file\n",file_name);
    return -1;
  }
  if(fwrite(f->data,1,(size_t)f->size,fp) != (size_t)f->size)
  {
    fprintf(stderr,"save_file(\"%s\"): write error\n",file_name);
    fclose(fp);
    return -1;
  }
  if(fclose(fp) != 0) // fclose() flushes the data: a full disk shows up here
  {
    fprintf(stderr,"save_file(\"%s\"): write error\n",file_name);
    return -1;
  }
  return 0;
}


//
// bytes_to_words(): 64 bytes -> 16 big-endian 32-bit words (what SHA1 expects)
//
// bytes 12 34 56 78 must become the number 0x12345678 (big-endian),
// so the first byte goes to the top 8 bits, the last byte to the bottom 8 bits
//

static inline void bytes_to_words(const u08_t *bytes,u32_t words[16])
{
  for(int i = 0;i < 16;i++)
    words[i] = ((u32_t)bytes[4 * i + 0] << 24) |
               ((u32_t)bytes[4 * i + 1] << 16) |
               ((u32_t)bytes[4 * i + 2] <<  8) |
               ((u32_t)bytes[4 * i + 3]      );
}


//
// sha1_buffer(): the complete SHA1 of size bytes (initial values + all chunks + padding)
//
// padding rule (RFC 3174, section 4):
//   message bytes, then 0x80, then zeros until (length % 64) == 56, then the message length IN BITS as an
//   8-byte big-endian number; the total is a multiple of 64, so the last 1 or 2 chunks are built in last[]
//

__attribute__((unused))
static void sha1_buffer(const u08_t *data,long size,u32_t hash[5])
{
  u08_t last[128]; // at most 2 chunks: up to 63 remaining bytes + 1 (0x80) + 8 (length) = 72 > 64
  u32_t words[16];
  long i;
  int n;

  // 1. initial hash values
  hash[0] = initial_H0;
  hash[1] = initial_H1;
  hash[2] = initial_H2;
  hash[3] = initial_H3;
  hash[4] = initial_H4;
  // 2. every COMPLETE 64-byte chunk of the file
  for(i = 0;i + 64 <= size;i += 64)
  {
    bytes_to_words(&data[i],words);
    sha1_update(words,hash);
  }
  // 3. the remaining 0..63 bytes + padding
  n = 0;
  for(;i < size;i++)
    last[n++] = data[i];
  last[n++] = 0x80;                                   // one 1 bit followed by seven 0 bits
  while(n % 64 != 56)
    last[n++] = 0x00;                                 // zeros until 8 bytes are left in the chunk
  for(int shift = 56;shift >= 0;shift -= 8)
    last[n++] = (u08_t)(((u64_t)size * 8u) >> shift); // size in bits, most significant byte first
  // 4. the last 1 or 2 chunks
  for(int j = 0;j < n;j += 64)
  {
    bytes_to_words(&last[j],words);
    sha1_update(words,hash);
  }
}


//
// sha1_to_hex(): the 5 hash words as the 40 hexadecimal digits printed by sha1sum
//

__attribute__((unused))
static void sha1_to_hex(const u32_t hash[5],char hex[41])
{
  for(int i = 0;i < 5;i++)
    sprintf(&hex[8 * i],"%08x",hash[i]);
}


//
// step 3: midstate + tail (requires aad_search.h and <string.h>)
//

#ifdef AAD_SEARCH

//
// build_job(): prepare the midstate and the tail for a nonce that starts at file offset nonce_offset
//
// returns 0 on success, -1 if the nonce is too far from the end (the tail would need > MAX_TAIL_CHUNKS chunks)
//

__attribute__((unused))
static int build_job(const file_buf_t *f,long nonce_offset,search_job_t *job)
{
  u32_t words[16];
  long start;
  int n_bytes,pos;

  memset(job,0,sizeof(*job)); // all tail words start at zero (so the zero padding is already there)
  if(nonce_offset < 0 || nonce_offset >= f->size)
  {
    fprintf(stderr,"build_job: nonce offset %ld outside the file\n",nonce_offset);
    return -1;
  }
  // 1. the tail starts at the beginning of the chunk that contains the nonce
  start = nonce_offset - nonce_offset % 64;
  // 2. how many tail chunks: file bytes from start + 1 (0x80) + 8 (length), rounded up to 64
  n_bytes = (int)(f->size - start);
  job->n_tail_chunks = (n_bytes + 1 + 8 + 63) / 64;
  if(job->n_tail_chunks > MAX_TAIL_CHUNKS)
  {
    fprintf(stderr,"build_job: nonce too far from the end of the file (%d tail chunks needed, max %d)\n",job->n_tail_chunks,MAX_TAIL_CHUNKS);
    return -1;
  }
  job->tail_file_offset = start;
  job->tail_file_size = n_bytes;
  job->nonce_pos = (int)(nonce_offset - start); // step 4: the digits are set with job_set_nonce()
  job->zero_bits = 32;                           // step 4: the assignment's target
  job->crc_pos = -1;                             // step 4: no CRC unless job_enable_crc() is called
  // 3. midstate: the same loop as sha1_buffer(), but it stops at the tail
  job->midstate[0] = initial_H0;
  job->midstate[1] = initial_H1;
  job->midstate[2] = initial_H2;
  job->midstate[3] = initial_H3;
  job->midstate[4] = initial_H4;
  for(long i = 0;i < start;i += 64)
  {
    bytes_to_words(&f->data[i],words);
    sha1_update(words,job->midstate);
  }
  // 4. tail = the rest of the file + padding, written byte by byte into the big-endian words
  for(pos = 0;pos < n_bytes;pos++)
    tail_set_byte(job->tail,pos,f->data[start + pos]);
  tail_set_byte(job->tail,pos,0x80u);                                   // zeros follow (memset above)
  for(int k = 0;k < 8;k++)                                              // size in bits, in the last 8 bytes
    tail_set_byte(job->tail,64 * job->n_tail_chunks - 8 + k,(u32_t)(((u64_t)f->size * 8u) >> (56 - 8 * k)));
  return 0;
}


//
// job_hash(): ONE attempt --- start from the midstate and hash the tail chunks
//
// tail is a (possibly modified) copy of job->tail; with job->tail itself it gives the SHA1 of the unmodified file
//

__attribute__((unused))
static void job_hash(const search_job_t *job,const u32_t *tail,u32_t hash[5])
{
  for(int i = 0;i < 5;i++)
    hash[i] = job->midstate[i];
  for(int c = 0;c < job->n_tail_chunks;c++)
    sha1_update((u32_t *)&tail[16 * c],hash);
}


//
// J2 (Group 2): job_prepare_crc_digits() --- build crc_const and crc_digit[] (see update_tail_crc()), once per job
//
//   the CRC register update r' = T[(r ^ b) & 0xFF] ^ (r >> 8) is linear in (r, b) (T[x ^ y] = T[x] ^ T[y]), so the raw
//   CRC of the covered bytes = (CRC with every nonce byte = 0) ^ (one term per nonce byte, computed from a zero register
//   with all the other bytes 0); a byte at tail offset p is followed by crc_pos - p - 1 more bytes
//   only used when the whole nonce is covered by the CRC and the tables fit (nonce_len * radix <= MAX_CRC_DIGIT_TABLE);
//   it is called by job_set_nonce() and job_enable_crc(), and does nothing until both were called
//

__attribute__((unused))
static u32_t crc_zero_bytes(u32_t r,int n) // n more zero bytes
{
  while(n-- > 0)
    r = png_crc_table[r & 0xFFu] ^ (r >> 8);
  return r;
}

__attribute__((unused))
static void job_prepare_crc_digits(search_job_t *job)
{
  u32_t r;

  job->crc_fast = 0;
  if(job->crc_pos < 0 || job->nonce_len < 1 || job->crc_from > job->nonce_pos ||
     job->nonce_pos + job->nonce_len > job->crc_pos || job->nonce_len * job->radix > MAX_CRC_DIGIT_TABLE)
    return; // the byte-by-byte loop handles every other case
  // crc_const: the normal computation with every nonce byte replaced by 0
  r = job->crc_init;
  for(int p = job->crc_from;p < job->crc_pos;p++)
  {
    u32_t b = (p >= job->nonce_pos && p < job->nonce_pos + job->nonce_len) ? 0u : tail_get_byte(job->tail,p);
    r = png_crc_table[(r ^ b) & 0xFFu] ^ (r >> 8);
  }
  job->crc_const = r ^ 0xFFFFFFFFu;
  // crc_digit[i * radix + d]: byte nonce_base[i] + d alone, from a zero register, then the bytes after it as zeros
  for(int i = 0;i < job->nonce_len;i++)
    for(int d = 0;d < job->radix;d++)
      job->crc_digit[i * job->radix + d] = crc_zero_bytes(png_crc_table[(job->nonce_base[i] + d) & 0xFFu],job->crc_pos - (job->nonce_pos + i) - 1);
  job->crc_fast = 1;
}


//
// step 4: job_set_nonce() --- describe the nonce that starts at the offset given to build_job()
//
//   nonce_len digits in base radix; nonce byte i = nonce_base[i] + digit i; hit = zero_bits trailing zero bits
//   returns 0 on success, -1 on bad values (the nonce must fit in the tail, bytes must stay <= 255)
//

__attribute__((unused))
static int job_set_nonce(search_job_t *job,int nonce_len,int radix,const u08_t *nonce_base,int zero_bits)
{
  if(nonce_len < 1 || nonce_len > MAX_NONCE_LEN || job->nonce_pos + nonce_len > job->tail_file_size)
  {
    fprintf(stderr,"job_set_nonce: the nonce must have 1..%d bytes and end inside the file\n",MAX_NONCE_LEN);
    return -1;
  }
  if(radix < 2 || radix > 256 || zero_bits < 1 || zero_bits > 32)
  {
    fprintf(stderr,"job_set_nonce: radix must be 2..256 and zero_bits 1..32\n");
    return -1;
  }
  for(int i = 0;i < nonce_len;i++)
    if((int)nonce_base[i] + radix - 1 > 255)
    {
      fprintf(stderr,"job_set_nonce: nonce_base[%d] + radix - 1 does not fit in a byte\n",i);
      return -1;
    }
  job->nonce_len = nonce_len;
  job->radix = radix;
  for(int i = 0;i < nonce_len;i++)
    job->nonce_base[i] = nonce_base[i];
  job->zero_bits = zero_bits;
  job_prepare_crc_digits(job); // J2 (only if job_enable_crc() was already called)
  return 0;
}


//
// step 4: job_enable_crc() (J1) --- the 4 bytes at file offset crc_offset hold the CRC of the bytes [cover_start, crc_offset)
//
//   for a PNG chunk: cover_start = offset of the 4-byte chunk type, crc_offset = offset just after the chunk data
//   the CRC must be inside the tail; the covered bytes before the first nonce byte are computed here ONCE
//   (call it after build_job(): it needs nonce_pos)
//

__attribute__((unused))
static int job_enable_crc(const file_buf_t *f,long cover_start,long crc_offset,search_job_t *job)
{
  long start = job->tail_file_offset;

  if(crc_offset < start || crc_offset + 4 > f->size || cover_start > crc_offset)
  {
    fprintf(stderr,"job_enable_crc: the CRC must be inside the tail\n");
    return -1;
  }
  // the bytes before the first nonce byte never change (build_job() set nonce_pos), so the CRC of the covered bytes
  // before it is computed here ONCE (like the midstate, but for the CRC); every attempt continues from there
  long fixed_end = start + job->nonce_pos;
  if(fixed_end > crc_offset)
    fixed_end = crc_offset;
  job->crc_pos = (int)(crc_offset - start);
  if(cover_start >= fixed_end)
  { // the CRC coverage starts after the fixed bytes
    job->crc_from = (int)(cover_start - start);
    job->crc_init = 0xFFFFFFFFu;
  }
  else
  {
    job->crc_from = (int)(fixed_end - start);
    job->crc_init = update_png_crc(0xFFFFFFFFu,(const char *)&f->data[cover_start],(int)(fixed_end - cover_start));
  }
  job_prepare_crc_digits(job); // J2 (only if job_set_nonce() was already called)
  return 0;
}


//
// step 4: apply_counter() --- write the nonce (and CRC) for a winning counter back into the file buffer
//
// engines only return counters; this turns a counter into the final file bytes (save it with a write in step 5)
//

__attribute__((unused))
static void apply_counter(const search_job_t *job,u64_t counter,file_buf_t *f)
{
  u32_t tail[MAX_TAIL_CHUNKS * 16];

  for(int i = 0;i < MAX_TAIL_CHUNKS * 16;i++)
    tail[i] = job->tail[i];
  write_nonce(job,tail,counter);
  for(int pos = 0;pos < job->tail_file_size;pos++)
    f->data[job->tail_file_offset + pos] = (u08_t)tail_get_byte(tail,pos);
}

#endif

#endif
