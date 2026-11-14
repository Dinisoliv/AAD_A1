//
// AAD_A1 --- step 4 test: the nonce part of the engine interface
//
// compile: cc -march=native -Wall -Wextra -Wshadow -Werror -O3 test_nonce.c -o test_nonce
// usage:   ./test_nonce        (run it from the AAD_A1 folder: it uses the files in examples/)
//
//   1. hit_mask() gives the right masks
//   2. the teacher's PDF: template + counter 004051364713 = deti_4_2_37_final.pdf, hash ...00000000
//   3. next_nonce() (odometer) always agrees with write_nonce() (divisions): PDF radix 10, PPM radix 2
//   4. PNG CRC (J1): rewriting the teacher's tEXt chunk recomputes exactly its current CRC; odometer + CRC agree
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "aad_data_types.h"
#include "aad_sha1_cpu.h"
#include "aad_search.h"
#include "aad_file_core.h"

static int n_failed = 0;

static void check(int ok,const char *what)
{
  printf("  [%s] %s\n",ok ? " ok " : "FAIL",what);
  if(!ok)
    n_failed++;
}

static long find_last(const file_buf_t *f,const char *text)
{
  long len = (long)strlen(text);
  for(long p = f->size - len;p >= 0;p--)
    if(memcmp(&f->data[p],text,(size_t)len) == 0)
      return p;
  return -1;
}

// odometer check: start at counter start, do steps next_nonce() calls, compare with write_nonce() every time
static int odometer_agrees(const search_job_t *job,u64_t start,int steps)
{
  u32_t a[MAX_TAIL_CHUNKS * 16],b[MAX_TAIL_CHUNKS * 16];
  memcpy(a,job->tail,sizeof(a));
  memcpy(b,job->tail,sizeof(b));
  write_nonce(job,a,start);
  for(int k = 1;k <= steps;k++)
  {
    next_nonce(job,a);
    write_nonce(job,b,start + (u64_t)k);
    if(memcmp(a,b,sizeof(a)) != 0)
      return 0;
  }
  return 1;
}

static void test_pdf(void)
{
  file_buf_t t,fin;
  search_job_t job;
  u32_t tail[MAX_TAIL_CHUNKS * 16],hash[5];
  u08_t base[12];
  char hex[41];
  long p;

  printf("2. teacher's PDF example (radix 10)\n");
  if(load_file("examples/deti_4_2_37_template.pdf",&t) != 0 || load_file("examples/deti_4_2_37_final.pdf",&fin) != 0)
  {
    check(0,"cannot load the example PDFs (run from the AAD_A1 folder)");
    return;
  }
  // the template has "%NNNNNNNNNNNN\nstartxref": the 12 digits start 13 bytes before "startxref"
  p = find_last(&t,"startxref");
  memset(base,'0',sizeof(base));
  if(p < 13 || build_job(&t,p - 13,&job) != 0 || job_set_nonce(&job,12,10,base,32) != 0)
  {
    check(0,"build_job/job_set_nonce on the template");
    return;
  }
  memcpy(tail,job.tail,sizeof(tail));
  write_nonce(&job,tail,4051364713ull);
  job_hash(&job,tail,hash);
  sha1_to_hex(hash,hex);
  check(strcmp(hex,"f04350e83b1f1bb340ae2c81f7b9b10e00000000") == 0,"write_nonce(004051364713) + job_hash = f04350e83b1f1bb340ae2c81f7b9b10e00000000");
  check((hash[4] & hit_mask(job.zero_bits)) == 0u,"... and it counts as a hit with zero_bits = 32");
  apply_counter(&job,4051364713ull,&t);
  check(t.size == fin.size && memcmp(t.data,fin.data,(size_t)t.size) == 0,"apply_counter() turns the template into deti_4_2_37_final.pdf, byte by byte");
  printf("3. odometer vs divisions\n");
  check(odometer_agrees(&job,999999000ull,2000),"PDF, radix 10, 12 digits, across 999999999 -> 1000000000 (carry through 9 digits)");
  check(odometer_agrees(&job,999999999999ull - 10u,20),"PDF, radix 10, wrap-around 999999999999 -> 000000000000");
  free(t.data);
  free(fin.data);
}

static void test_ppm(void)
{
  file_buf_t f;
  search_job_t job;
  u08_t base[40];

  if(load_file("examples/example_frame_001.ppm",&f) != 0)
  {
    check(0,"cannot load the example PPM");
    return;
  }
  for(int i = 0;i < 40;i++)
    base[i] = f.data[f.size - 40 + i] & 0xFEu; // clear the least significant bit: the digit (0 or 1) goes there
  if(build_job(&f,f.size - 40,&job) != 0 || job_set_nonce(&job,40,2,base,32) != 0)
    check(0,"build_job/job_set_nonce on the PPM");
  else
    check(odometer_agrees(&job,(1ull << 20) - 3000u,6000),"PPM, radix 2, 40 bits (carry across many bits)");
  free(f.data);
}

static void test_png(void)
{
  file_buf_t f;
  search_job_t job;
  long p = 8,type_pos = -1,text_end = -1;

  printf("4. PNG CRC (J1)\n");
  if(load_file("examples/example_frame_001_final.png",&f) != 0)
  {
    check(0,"cannot load the example PNG");
    return;
  }
  // walk the chunks: 4-byte length, 4-byte type, data, 4-byte CRC (the first 8 bytes are the PNG signature)
  while(p + 12 <= f.size)
  {
    long len = ((long)f.data[p] << 24) | ((long)f.data[p + 1] << 16) | ((long)f.data[p + 2] << 8) | (long)f.data[p + 3];
    if(memcmp(&f.data[p + 4],"tEXt",4) == 0)
    {
      type_pos = p + 4;
      text_end = p + 8 + len;
    }
    p += 12 + len;
  }
  if(text_end < 0)
  {
    check(0,"no tEXt chunk found");
    free(f.data);
    return;
  }
  // nonce = the last 8 text bytes as radix 256 digits with base 0 (so digit = byte); write the CURRENT value back:
  // nothing may change, so the recomputed CRC must be exactly the CRC already in the file
  u08_t base[8] = { 0,0,0,0,0,0,0,0 };
  u64_t value = 0;
  for(int i = 0;i < 8;i++)
    value = (value << 8) | f.data[text_end - 8 + i];
  if(build_job(&f,text_end - 8,&job) != 0 || job_set_nonce(&job,8,256,base,32) != 0 || job_enable_crc(&f,type_pos,text_end,&job) != 0)
  {
    check(0,"build_job/job_set_nonce/job_enable_crc on the PNG");
    free(f.data);
    return;
  }
  u32_t tail[MAX_TAIL_CHUNKS * 16],hash[5];
  char hex[41];
  memcpy(tail,job.tail,sizeof(tail));
  write_nonce(&job,tail,value);
  check(memcmp(tail,job.tail,sizeof(tail)) == 0,"rewriting the current text recomputes exactly the current tEXt CRC");
  job_hash(&job,tail,hash);
  sha1_to_hex(hash,hex);
  check(strcmp(hex,"45f68fdc554bebbe4543626b790ddab100000000") == 0,"... and the hash is still the teacher's 45f68fdc554bebbe4543626b790ddab100000000");
  check(odometer_agrees(&job,value - 1000u,2000),"odometer + CRC agree with write_nonce + CRC (radix 256)");
  free(f.data);
}

int main(void)
{
  printf("1. hit_mask()\n");
  check(hit_mask(32) == 0xFFFFFFFFu && hit_mask(16) == 0xFFFFu && hit_mask(1) == 1u,"masks for 32, 16 and 1 zero bits");
  test_pdf();
  test_ppm();
  test_png();
  printf(n_failed == 0 ? "ALL OK\n" : "%d TEST(S) FAILED\n",n_failed);
  return n_failed != 0;
}
