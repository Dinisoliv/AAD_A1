//
// AAD_A1 --- file format front-ends: load a file, decide WHERE the nonce goes, build the search job
//
// step 5 (common part): a minimal PPM front-end, so the scalar engine can be tested on a real file (L1)
// Group 1 adds: PDF (comment before "startxref"), PPM improvements
// Group 2 adds: PNG (tEXt chunk + job_enable_crc()), the extra file type
//
// requires: aad_search.h, aad_file_core.h, <string.h>
//

#ifndef AAD_FORMATS
#define AAD_FORMATS

#include <ctype.h>


//
// PPM (binary P6, max value 255): header "P6\nWIDTH HEIGHT\n255\n" followed by 3*WIDTH*HEIGHT bytes of RGB data
//
// the nonce is the least significant bit of the last nonce_len RGB bytes (radix 2, nonce_base = byte & 0xFE)
// changing only the LSB of a colour (0..255) is invisible
//
// M2: if the last (partial) chunk has 36..55 file bytes, those bytes ARE the nonce: nonce + padding then fit in ONE
//     chunk, so one attempt = one sha1_update() (about 2x faster); otherwise 40 bytes (the tail may need 2 chunks)
//     (55 is the most that fits: 55 + 1 (0x80) + 8 (length) = 64; 36 bits still give 2^36 >> 2^32 counters)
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
     max_value != 255 || !isspace(f->data[header_size]))
  {
    fprintf(stderr,"prepare_ppm(\"%s\"): not a binary P6 PPM file with max value 255\n",file_name);
    return -1;
  }
  header_size++; // exactly one white-space character separates the header from the RGB data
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
// prepare_file(): choose the front-end from the file extension (Group 1/2 add their formats here)
//

__attribute__((unused))
static int prepare_file(const char *file_name,int zero_bits,file_buf_t *f,search_job_t *job)
{
  const char *ext = strrchr(file_name,'.');

  if(ext != NULL && strcmp(ext,".ppm") == 0)
    return prepare_ppm(file_name,zero_bits,f,job);
  fprintf(stderr,"prepare_file(\"%s\"): unsupported file type (supported so far: .ppm)\n",file_name);
  return -1;
}

#endif
