//
// AAD_A1 --- file format front-ends: load a file, decide WHERE the nonce goes, build the search job
//
// step 5 (common part): a minimal PPM front-end, so the scalar engine can be tested on a real file (L1)
// Group 1 adds: PDF (comment before "startxref", prepare_pdf below), PPM improvements
// Group 2 adds: PNG (tEXt chunk + job_enable_crc()), the extra file type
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
  fprintf(stderr,"prepare_file(\"%s\"): unsupported file type (supported so far: .ppm, .pdf)\n",file_name);
  return -1;
}

#endif
