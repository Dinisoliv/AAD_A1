//
// AAD_A1 --- file format front-ends: load a file, decide WHERE the nonce goes, build the search job
//
// step 5 (common part): a minimal PPM front-end, so the scalar engine can be tested on a real file (L1)
// Group 1 adds: PDF (comment before "startxref", prepare_pdf below), PPM improvements
// Group 2 adds: PNG (tEXt chunk + job_enable_crc()), the extra file type: GZIP (empty extra member, nonce in its comment)
//
// requires: aad_search.h, aad_file_core.h, <string.h>
//

#ifndef AAD_FORMATS
#define AAD_FORMATS


//
// PPM (binary P6, max value 255): header "P6\nWIDTH HEIGHT\n255\n" followed by 3*WIDTH*HEIGHT bytes of RGB data
//
// the nonce is the least significant bit of the last nonce_len RGB bytes (radix 2, nonce_base = byte & 0xFE)
// changing only the LSB of a colour (0..255) is invisible
//
// M2: if the last (partial) chunk has 36..55 file bytes, those bytes ARE the nonce: nonce + padding then fit in ONE
//     chunk, so one attempt = one sha1_update() (about 2x faster); otherwise 40 bytes (the tail may need 2 chunks)
//     (55 is the most that fits: 55 + 1 (0x80) + 8 (length) = 64; 36 bits still give 2^36 >> 2^32 counters)
// PPA: the same header rule as the teacher's read_ppm_file() (aad_ppm.h): no '#' comments, max value 255,
//      and exactly one '\n' after it, so every file we accept (and write) is also read by the teacher's code
//

__attribute__((unused))
static int prepare_ppm(const char *file_name,int zero_bits,file_buf_t *f,search_job_t *job)
{
  int width,height,max_value,header_size = 0,nonce_len,last;
  u08_t base[MAX_NONCE_LEN];

  if(load_file(file_name,f) != 0)
    return -1;
  // header: %n stores how many characters sscanf() consumed (= where the max value ends)
  if(f->size < 16 || sscanf((const char *)f->data,"P6 %d %d %d%n",&width,&height,&max_value,&header_size) != 3 ||
     max_value != 255 || f->data[header_size] != '\n')
  {
    fprintf(stderr,"prepare_ppm(\"%s\"): not a binary P6 PPM file with max value 255 followed by a new line\n",file_name);
    return -1;
  }
  header_size++; // exactly one '\n' separates the header from the RGB data (PPA)
  if(f->size != (long)header_size + 3L * width * height)
  {
    fprintf(stderr,"prepare_ppm(\"%s\"): file size does not match the header\n",file_name);
    return -1;
  }
  // M2: how many nonce bytes
  last = (int)(f->size % 64);
  nonce_len = (last >= 36 && last <= 55) ? last : 40;
  if(3L * width * height < nonce_len)
  {
    fprintf(stderr,"prepare_ppm(\"%s\"): image too small for a %d-bit nonce\n",file_name,nonce_len);
    return -1;
  }
  // the digit (0 or 1) goes in the least significant bit, so the base is the byte with that bit cleared
  for(int i = 0;i < nonce_len;i++)
    base[i] = f->data[f->size - nonce_len + i] & 0xFEu;
  if(build_job(f,f->size - nonce_len,job) != 0 || job_set_nonce(job,nonce_len,2,base,zero_bits) != 0)
    return -1;
  return 0;
}


//
// helpers for front-ends that change the file size
//

// find_last(): offset of the LAST occurrence of text in the file, -1 if none
__attribute__((unused))
static long find_last(const file_buf_t *f,const char *text)
{
  long len = (long)strlen(text);
  for(long p = f->size - len;p >= 0;p--)
    if(memcmp(&f->data[p],text,(size_t)len) == 0)
      return p;
  return -1;
}

// file_insert(): open a gap of n bytes at offset pos (the gap keeps its old bytes: the caller writes it)
// realloc keeps FILE_EXTRA_BYTES spare bytes after the data; returns 0 on success, -1 if out of memory
__attribute__((unused))
static int file_insert(file_buf_t *f,long pos,long n)
{
  u08_t *data = (u08_t *)realloc(f->data,(size_t)(f->size + n + FILE_EXTRA_BYTES));
  if(data == NULL)
  {
    fprintf(stderr,"file_insert: out of memory\n");
    return -1;
  }
  memmove(&data[pos + n],&data[pos],(size_t)(f->size - pos));
  f->data = data;
  f->size += n;
  return 0;
}


//
// PDF (Group 1): a comment line "%" + F spaces + 12 decimal digits + "\n" just before the LAST "startxref" line
//
//   ...trailer <<...>>\n%   004051364713\nstartxref\n8179\n%%EOF\n
//                       └── the comment ──┘
//   inserting it there is safe: the number after startxref points to the xref table, which is EARLIER in the file
//   nonce: 12 digits, radix 10, base '0' (like the teacher; 10^12 ~ 2^40 counters, far more than the 2^32 needed)
//
// PA: F (0..63 filler spaces) is the smallest value that puts digits + rest of the file + padding in ONE tail chunk
//     (digit start q = offset % 64; one chunk needs q + 12 + 1 + R + 9 <= 64, R = bytes from "startxref" to the end);
//     if no F works (very long trailer) F = 0 and the tail has 2 chunks; for the teacher's original PDF F = 0,
//     which gives exactly the teacher's template layout
// PB: if the line before "startxref" already is "%" + spaces + 12 chars in [0-9N] (the teacher's template, or one of
//     our _final.pdf files), it is reused in place and nothing is inserted
//

#define PDF_DIGITS 12

// PB: offset of the 12 digits of an existing nonce comment that ends just before offset p, or -1
__attribute__((unused))
static long pdf_existing_comment(const file_buf_t *f,long p)
{
  long end = p - 1; // the '\n' that ends the comment line
  long s;

  if(end < PDF_DIGITS + 1 || f->data[end] != '\n')
    return -1;
  for(s = end - 1;s >= 0 && f->data[s] != '\n' && f->data[s] != '\r';s--)
    ; // s + 1 = start of the comment line
  s++;
  if(f->data[s] != '%' || end - s < PDF_DIGITS + 1)
    return -1;
  for(long i = end - PDF_DIGITS;i < end;i++)
    if(!((f->data[i] >= '0' && f->data[i] <= '9') || f->data[i] == 'N'))
      return -1;
  for(long i = s + 1;i < end - PDF_DIGITS;i++)
    if(f->data[i] != ' ')
      return -1;
  return end - PDF_DIGITS;
}

__attribute__((unused))
static int prepare_pdf(const char *file_name,int zero_bits,file_buf_t *f,search_job_t *job)
{
  u08_t base[PDF_DIGITS];
  long p,digits;

  if(load_file(file_name,f) != 0)
    return -1;
  // 1. a PDF with a "startxref" at the start of a line
  p = find_last(f,"startxref");
  if(f->size < 5 || memcmp(f->data,"%PDF-",5) != 0 || p < 0 || (p > 0 && f->data[p - 1] != '\n' && f->data[p - 1] != '\r'))
  {
    fprintf(stderr,"prepare_pdf(\"%s\"): not a PDF file with a startxref line\n",file_name);
    free(f->data);
    f->data = NULL;
    return -1;
  }
  // 2. PB: reuse an existing nonce comment, or PA: insert a new one with F filler spaces
  digits = pdf_existing_comment(f,p);
  if(digits < 0)
  {
    long rest = f->size - p; // R: "startxref" ... end of file
    int filler = 0;
    for(int k = 0;k < 64;k++)
      if((p + 1 + k) % 64 + PDF_DIGITS + 1 + rest + 9 <= 64)
      {
        filler = k;
        break;
      }
    if(file_insert(f,p,1 + filler + PDF_DIGITS + 1) != 0)
    {
      free(f->data);
      f->data = NULL;
      return -1;
    }
    f->data[p] = '%';
    memset(&f->data[p + 1],' ',(size_t)filler);
    digits = p + 1 + filler;
    memset(&f->data[digits],'0',PDF_DIGITS);
    f->data[digits + PDF_DIGITS] = '\n';
  }
  // 3. the job: 12 decimal digits
  memset(base,'0',sizeof(base));
  if(build_job(f,digits,job) != 0 || job_set_nonce(job,PDF_DIGITS,10,base,zero_bits) != 0)
  {
    free(f->data);
    f->data = NULL;
    return -1;
  }
  return 0;
}


//
// PNG (Group 2): a tEXt chunk with keyword "counter" and a decimal text, inserted just before the IEND chunk
//
//   ...IDAT | len "tEXt" "counter\0" F*'0' 12 digits CRC | 0 "IEND" CRC
//   a PNG is a signature + chunks (4-byte big-endian data length, 4-byte type, data, 4-byte CRC of type + data);
//   decoders ignore tEXt chunks, so the image does not change; the CRC is recomputed on every attempt (J1)
//   nonce: the last 12 digits (radix 10, base '0'), like the teacher's example_frame_001_final.png
//
// PNA: F (0..63 extra leading '0's in the text) puts the digits at the LATEST position that still fits digits + CRC +
//      IEND + padding in ONE tail chunk (digit start q = offset % 64; one chunk needs q + 12 + 4 + 12 + 9 <= 64, so q = 27):
//      the later the digits that change, the more SHA1 rounds an engine can compute once (rounds 0..NK-1 use only the
//      words before the first changing byte: the CUDA fast kernels); the text stays a plain decimal number;
//      F = 0 gives exactly the teacher's layout
// PNB: if the chunk before IEND already is a "counter" tEXt chunk with >= 12 digits (the teacher's _final.png, or one
//      of ours), it is reused in place and nothing is inserted (the last 12 digits are the nonce)
//

#define PNG_DIGITS 12

__attribute__((unused))
static u32_t png_get_u32(const u08_t *p)
{
  return ((u32_t)p[0] << 24) | ((u32_t)p[1] << 16) | ((u32_t)p[2] << 8) | (u32_t)p[3];
}

__attribute__((unused))
static void png_put_u32(u08_t *p,u32_t v)
{
  p[0] = (u08_t)(v >> 24);
  p[1] = (u08_t)(v >> 16);
  p[2] = (u08_t)(v >>  8);
  p[3] = (u08_t)v;
}

// png_setup(): f already loaded; filler < 0 chooses F automatically (PNA), filler >= 0 forces it (used by the tests)
// on success the file buffer holds the PNG with the tEXt chunk and the job is ready; returns 0 or -1 (f->data kept)
__attribute__((unused))
static int png_setup(const char *file_name,int zero_bits,int filler,file_buf_t *f,search_job_t *job)
{
  static const u08_t signature[8] = { 0x89,'P','N','G','\r','\n',0x1A,'\n' };
  static const char keyword[] = "counter"; // + the '\0' separator = 8 bytes
  long p = 8,prev = -1,iend = -1,type_pos,crc_pos,digits;
  u08_t base[PNG_DIGITS];

  // 1. walk the chunks: remember the last one before IEND, and IEND itself (it must be the last chunk, empty)
  if(f->size < 8 + 12 || memcmp(f->data,signature,8) != 0)
  {
    fprintf(stderr,"png_setup(\"%s\"): not a PNG file\n",file_name);
    return -1;
  }
  while(p + 12 <= f->size)
  {
    long len = (long)png_get_u32(&f->data[p]);
    if(len > f->size - p - 12)
      break; // chunk does not fit: bad file
    if(memcmp(&f->data[p + 4],"IEND",4) == 0)
    {
      if(len == 0 && p + 12 == f->size)
        iend = p;
      break;
    }
    prev = p;
    p += 12 + len;
  }
  if(iend < 0)
  {
    fprintf(stderr,"png_setup(\"%s\"): bad chunk structure (IEND missing, not empty or not last)\n",file_name);
    return -1;
  }
  // 2. PNB: reuse an existing "counter" tEXt chunk just before IEND
  digits = -1;
  if(prev >= 0 && memcmp(&f->data[prev + 4],"tEXt",4) == 0)
  {
    long len = (long)png_get_u32(&f->data[prev]),text = prev + 8 + (long)sizeof(keyword);
    int ok = (len >= (long)sizeof(keyword) + PNG_DIGITS && memcmp(&f->data[prev + 8],keyword,sizeof(keyword)) == 0);
    for(long i = text;ok && i < prev + 8 + len;i++)
      ok = (f->data[i] >= '0' && f->data[i] <= '9');
    if(ok)
    {
      type_pos = prev + 4;
      crc_pos = prev + 8 + len;
      digits = crc_pos - PNG_DIGITS;
    }
  }
  // 3. PNA: insert a new chunk before IEND
  if(digits < 0)
  {
    if(filler < 0) // PNA: digits start at byte 27 of a chunk
      filler = (int)((27 - (iend + 8 + (long)sizeof(keyword)) % 64 + 64) % 64);
    long len = (long)sizeof(keyword) + filler + PNG_DIGITS;
    if(file_insert(f,iend,12 + len) != 0)
      return -1;
    png_put_u32(&f->data[iend],(u32_t)len);
    memcpy(&f->data[iend + 4],"tEXt",4);
    memcpy(&f->data[iend + 8],keyword,sizeof(keyword)); // includes the '\0' separator
    memset(&f->data[iend + 8 + sizeof(keyword)],'0',(size_t)(filler + PNG_DIGITS));
    type_pos = iend + 4;
    crc_pos = iend + 8 + len;
    digits = crc_pos - PNG_DIGITS;
    png_put_u32(&f->data[crc_pos],compute_png_crc((const char *)&f->data[type_pos],(int)(crc_pos - type_pos)));
  }
  // 4. the job: 12 decimal digits + the chunk CRC
  memset(base,'0',sizeof(base));
  if(build_job(f,digits,job) != 0 || job_set_nonce(job,PNG_DIGITS,10,base,zero_bits) != 0 ||
     job_enable_crc(f,type_pos,crc_pos,job) != 0)
    return -1;
  return 0;
}

__attribute__((unused))
static int prepare_png(const char *file_name,int zero_bits,file_buf_t *f,search_job_t *job)
{
  if(load_file(file_name,f) != 0)
    return -1;
  if(png_setup(file_name,zero_bits,-1,f,job) != 0)
  {
    free(f->data);
    f->data = NULL;
    return -1;
  }
  return 0;
}


//
// GZIP (Group 2, extra file type): an EMPTY extra member at the end, whose header comment holds the nonce
//
//   [original member(s)] | 1f 8b 08 10 00000000 00 ff | F*'0' 12 digits \0 | 03 00 | 00000000 | 00000000
//                          header: FLG = FCOMMENT,      comment (nonce)       empty    CRC32 of  size of
//                          MTIME 0, XFL 0, OS 255                             deflate  no data   no data
//   a gzip file may hold several members (RFC 1952); decompressors output them one after the other, so a member with
//   no data changes nothing: zcat gives exactly the same bytes, and there is no CRC to update (the CRC of nothing is 0)
//   nonce: the last 12 digits (radix 10, base '0'), like the PDF and PNG front-ends
//   "03 00" is an empty final deflate block with fixed Huffman codes (what gzip itself writes for empty input)
//
// GZA: F (0..63 extra leading '0's) puts the digits at the LATEST position that still fits digits + 11 fixed bytes +
//      padding in ONE tail chunk (digit start q = offset % 64; one chunk needs q + 12 + 11 + 9 <= 64, so q = 32),
//      for the most precomputed SHA1 rounds (see PNA)
// GZB: if the file already ends with such a member (our header, >= 12 digits, \0, 03 00, 8 zero bytes) it is reused
//      in place and nothing is appended (the last 12 digits are the nonce)
// GZC: only the magic bytes are checked here; search_tests checks the results with gzip -t and zcat
//

#define GZ_DIGITS 12

__attribute__((unused))
static int prepare_gzip(const char *file_name,int zero_bits,file_buf_t *f,search_job_t *job)
{
  static const u08_t header[10] = { 0x1F,0x8B,0x08,0x10,0,0,0,0,0,0xFF }; // our member: FLG = FCOMMENT, OS = unknown
  static const u08_t trailer[11] = { 0,0x03,0,0,0,0,0,0,0,0,0 };         // end of comment, empty deflate, CRC32, size
  long digits = -1;
  u08_t base[GZ_DIGITS];

  if(load_file(file_name,f) != 0)
    return -1;
  if(f->size < 18 || f->data[0] != 0x1F || f->data[1] != 0x8B || f->data[2] != 0x08)
  {
    fprintf(stderr,"prepare_gzip(\"%s\"): not a gzip file\n",file_name);
    free(f->data);
    f->data = NULL;
    return -1;
  }
  // 1. GZB: reuse our member if the file already ends with it
  if(f->size >= 10 + GZ_DIGITS + 11 && memcmp(&f->data[f->size - 11],trailer,11) == 0)
  {
    long p = f->size - 11; // one past the last digit
    while(p > 0 && f->data[p - 1] >= '0' && f->data[p - 1] <= '9')
      p--;
    if(f->size - 11 - p >= GZ_DIGITS && p >= 10 && memcmp(&f->data[p - 10],header,10) == 0)
      digits = f->size - 11 - GZ_DIGITS;
  }
  // 2. GZA: append a new member
  if(digits < 0)
  {
    long start = f->size;
    int filler = (int)((32 - (start + 10) % 64 + 64) % 64); // GZA: digits start at byte 32 of a chunk
    if(file_insert(f,start,10 + filler + GZ_DIGITS + 11) != 0)
    {
      free(f->data);
      f->data = NULL;
      return -1;
    }
    memcpy(&f->data[start],header,10);
    memset(&f->data[start + 10],'0',(size_t)(filler + GZ_DIGITS));
    memcpy(&f->data[start + 10 + filler + GZ_DIGITS],trailer,11);
    digits = start + 10 + filler;
  }
  // 3. the job: 12 decimal digits, no CRC
  memset(base,'0',sizeof(base));
  if(build_job(f,digits,job) != 0 || job_set_nonce(job,GZ_DIGITS,10,base,zero_bits) != 0)
  {
    free(f->data);
    f->data = NULL;
    return -1;
  }
  return 0;
}


//
// prepare_file(): choose the front-end from the file extension (Group 1/2 add their formats here)
//

__attribute__((unused))
static int prepare_file(const char *file_name,int zero_bits,file_buf_t *f,search_job_t *job)
{
  const char *ext = strrchr(file_name,'.');

  if(ext != NULL && strcmp(ext,".ppm") == 0)
    return prepare_ppm(file_name,zero_bits,f,job);
  if(ext != NULL && strcmp(ext,".pdf") == 0)
    return prepare_pdf(file_name,zero_bits,f,job);
  if(ext != NULL && strcmp(ext,".png") == 0)
    return prepare_png(file_name,zero_bits,f,job);
  if(ext != NULL && (strcmp(ext,".gz") == 0 || strcmp(ext,".tgz") == 0))
    return prepare_gzip(file_name,zero_bits,f,job);
  fprintf(stderr,"prepare_file(\"%s\"): unsupported file type (supported so far: .ppm, .pdf, .png, .gz, .tgz)\n",file_name);
  return -1;
}

#endif
