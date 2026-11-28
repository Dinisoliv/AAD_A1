//
// AAD_A1 --- correctness tests for the common part (step 6): run after ANY change, and for every new engine
//
// compile: cc -march=native -Wall -Wextra -Wshadow -Werror -O3 search_tests.c -o search_tests
// usage:   ./search_tests          (from the AAD_A1 folder: it uses the files in examples/ and the sha1sum program)
//
//   1. SHA1          sha1_buffer() = the real sha1sum program (S1), for all padding edge cases and the example files
//   2. midstate      for every nonce position near the end of every example file, midstate + tail = full SHA1
//   3. nonce         byte helpers, hit_mask(), odometer = divisions (carries, wrap-around)
//   4. teacher       PDF template + counter 004051364713 = the teacher's final PDF; PNG tEXt CRC recomputed exactly
//   5. PPM front-end 1-chunk and 2-chunk nonce sizing, a 32-bit hit read by the teacher's aad_ppm.h, bad files rejected
//   5b. PDF front-end comment inserted before startxref reproduces the teacher's final PDF; template reused; filler alignment
//   5c. PNG front-end "counter" tEXt chunk before IEND: 1 tail chunk, good CRCs, reproduces the teacher's final PNG; chunk reused;
//                    per-digit CRC tables (J2) = byte-by-byte CRC
//   5d. GZIP front-end empty extra member, nonce in its comment: 1 tail chunk, gzip -t and gzip -dc give the original; member reused
//   6. engines (R1)  every engine in aad_engines.h finds EXACTLY the same hits as the scalar engine,
//                    (in any order: SIMD lanes and GPU threads report hits out of order),
//                    and every scalar hit is checked with a full SHA1 of the modified file
//   7. server + clients  the job as text (job_to_text -> job_from_text, + rebuilt CRC tables) gives the same job;
//                    bad lines are rejected
//
// a new engine is tested just by adding it to aad_engines.h and running this program again
//

#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include "aad_data_types.h"
#include "aad_sha1_cpu.h"
#include "aad_search.h"
#include "aad_file_core.h"
#include "aad_formats.h"
#include "aad_engines.h"
#include "aad_ppm.h" // the teacher's PPM reader: an independent check that our output PPM is still valid (PPB)
#include "aad_net.h" // server + clients: the job as text

static int n_checks = 0,n_failed = 0;

// silence stderr while a test provokes error messages on purpose: file descriptor 2 goes to /dev/null and back
// (POSIX dup/dup2; assigning to the stderr variable only compiles with glibc, not with e.g. Emscripten's C library)
static int quiet_begin(void)
{
  fflush(stderr);
  int saved = dup(2),null = open("/dev/null",O_WRONLY);
  if(saved >= 0 && null >= 0)
    (void)dup2(null,2);
  if(null >= 0)
    close(null);
  return saved;
}

static void quiet_end(int saved)
{
  fflush(stderr);
  if(saved >= 0)
  {
    (void)dup2(saved,2);
    close(saved);
  }
}

static void check(int ok,const char *what)
{
  n_checks++;
  if(!ok)
    n_failed++;
  printf("  [%s] %s\n",ok ? " ok " : "FAIL",what);
}

static void section(const char *title)
{
  printf("%s\n",title);
}


//
// helpers
//

static u32_t lcg_state = 2026u; // fixed seed: the "random" data is the same on every run (reproducible)

static u08_t pseudo_random_byte(void)
{
  lcg_state = 3134521u * lcg_state + 1u;
  return (u08_t)(lcg_state >> 23);
}

static int write_bytes(const char *file_name,const u08_t *data,long size)
{
  FILE *fp = fopen(file_name,"wb");
  if(fp == NULL)
    return -1;
  int ok = (fwrite(data,1,(size_t)size,fp) == (size_t)size);
  return (fclose(fp) == 0 && ok) ? 0 : -1;
}

// the hash printed by the real sha1sum program ("" if it could not be run)
static void sha1sum_of_file(const char *file_name,char hex[41])
{
  char command[600];
  snprintf(command,sizeof(command),"sha1sum '%s' 2>/dev/null",file_name);
  hex[0] = '\0';
  FILE *fp = popen(command,"r");
  if(fp != NULL)
  {
    if(fread(hex,1,40,fp) != 40)
      hex[0] = '\0';
    hex[40] = '\0';
    pclose(fp);
  }
}

// next_nonce() repeated steps times must always equal write_nonce(start + k)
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

static const char *example_files[] =
{
  "examples/deti_4_2_37_original.pdf",
  "examples/deti_4_2_37_template.pdf",
  "examples/deti_4_2_37_final.pdf",
  "examples/example_frame_001.ppm",
  "examples/example_frame_001_original.png",
  "examples/example_frame_001_final.png",
};
#define N_EXAMPLES ((int)(sizeof(example_files) / sizeof(example_files[0])))


//
// 1. SHA1 against the real sha1sum program
//

static void test_sha1(void)
{
  static const long sizes[] = { 0,1,2,3,4,54,55,56,57,58,62,63,64,65,66,118,119,120,121,127,128,129,1000,4095,4096,4097,100001 };
  static u08_t data[100001];
  char tmp[] = "/tmp/aad_search_tests_XXXXXX",mine[41],theirs[41],what[200];
  u32_t hash[5];
  int fd,wrong = 0;

  section("1. SHA1 vs the sha1sum program");
#ifdef __EMSCRIPTEN__
  // WebAssembly cannot run other programs (popen); the same C code is checked by the native build
  printf("  [skip] sha1sum comparisons (WebAssembly cannot run other programs)\n");
  (void)sizes; (void)data; (void)tmp; (void)mine; (void)theirs; (void)what; (void)hash; (void)fd; (void)wrong;
  (void)sha1sum_of_file;
  return;
#endif
  fd = mkstemp(tmp);
  if(fd < 0)
  {
    check(0,"cannot create a temporary file");
    return;
  }
  close(fd);
  for(int s = 0;s < (int)(sizeof(sizes) / sizeof(sizes[0]));s++)
  {
    for(long i = 0;i < sizes[s];i++)
      data[i] = pseudo_random_byte();
    if(write_bytes(tmp,data,sizes[s]) != 0)
    {
      wrong++;
      continue;
    }
    sha1_buffer(data,sizes[s],hash);
    sha1_to_hex(hash,mine);
    sha1sum_of_file(tmp,theirs);
    if(theirs[0] == '\0' || strcmp(mine,theirs) != 0)
      wrong++;
  }
  unlink(tmp);
  snprintf(what,sizeof(what),"%d sizes from 0 to 100001 bytes (every padding edge: 55/56, 63/64/65, 119/120, ...)",(int)(sizeof(sizes) / sizeof(sizes[0])));
  check(wrong == 0,what);
  for(int e = 0;e < N_EXAMPLES;e++)
  {
    file_buf_t f;
    if(load_file(example_files[e],&f) != 0)
    {
      check(0,example_files[e]);
      continue;
    }
    sha1_buffer(f.data,f.size,hash);
    sha1_to_hex(hash,mine);
    sha1sum_of_file(example_files[e],theirs);
    snprintf(what,sizeof(what),"%s (%s)",example_files[e],theirs);
    check(theirs[0] != '\0' && strcmp(mine,theirs) == 0,what);
    free(f.data);
  }
}


//
// 2. midstate + tail at every nonce position near the end of every example file
//

static void test_midstate(void)
{
  char what[200];

  section("2. midstate + tail = full SHA1, every nonce position in the last 300 bytes");
  for(int e = 0;e < N_EXAMPLES;e++)
  {
    file_buf_t f;
    search_job_t job;
    u32_t full[5],fast[5];
    int accepted = 0,rejected = 0,wrong = 0;

    if(load_file(example_files[e],&f) != 0)
    {
      check(0,example_files[e]);
      continue;
    }
    sha1_buffer(f.data,f.size,full);
    // build_job() prints a message for every position that is too far from the end: silence stderr meanwhile
    int quiet = quiet_begin();
    for(long off = (f.size > 300) ? f.size - 300 : 0;off < f.size;off++)
    {
      if(build_job(&f,off,&job) != 0)
      {
        rejected++;
        continue;
      }
      accepted++;
      job_hash(&job,job.tail,fast);
      if(memcmp(full,fast,sizeof(full)) != 0)
        wrong++;
    }
    quiet_end(quiet);
    snprintf(what,sizeof(what),"%s: %d positions ok, %d rejected (tail > %d chunks)",example_files[e],accepted - wrong,rejected,MAX_TAIL_CHUNKS);
    check(wrong == 0 && accepted > 0 && rejected > 0,what);
    free(f.data);
  }
}


//
// 3. nonce helpers
//

static void test_nonce_helpers(void)
{
  u32_t tail[MAX_TAIL_CHUNKS * 16];
  int ok = 1;

  section("3. nonce helpers");
  memset(tail,0,sizeof(tail));
  for(int pos = 0;pos < 64 * MAX_TAIL_CHUNKS;pos++)
    tail_set_byte(tail,pos,(u32_t)(pos * 7 + 3));
  for(int pos = 0;pos < 64 * MAX_TAIL_CHUNKS;pos++)
    if(tail_get_byte(tail,pos) != ((u32_t)(pos * 7 + 3) & 0xFFu))
      ok = 0;
  tail[0] = 0;
  tail_set_byte(tail,0,0x12); tail_set_byte(tail,1,0x34); tail_set_byte(tail,2,0x56); tail_set_byte(tail,3,0x78);
  check(ok && tail[0] == 0x12345678u,"tail_set_byte/tail_get_byte round-trip; bytes 12 34 56 78 = word 0x12345678");
  check(hit_mask(32) == 0xFFFFFFFFu && hit_mask(16) == 0xFFFFu && hit_mask(1) == 1u,"hit_mask(32/16/1)");
}


//
// 4. the teacher's examples (also checks odometer carries on real jobs)
//

static void test_teacher_pdf(void)
{
  file_buf_t t,fin;
  search_job_t job;
  u32_t tail[MAX_TAIL_CHUNKS * 16],hash[5];
  u08_t base[12];
  char hex[41];
  long p;

  if(load_file("examples/deti_4_2_37_template.pdf",&t) != 0 || load_file("examples/deti_4_2_37_final.pdf",&fin) != 0)
  {
    check(0,"cannot load the example PDFs");
    return;
  }
  p = find_last(&t,"startxref"); // "%NNNNNNNNNNNN\nstartxref": the 12 digits start 13 bytes before it
  memset(base,'0',sizeof(base));
  if(p < 13 || build_job(&t,p - 13,&job) != 0 || job_set_nonce(&job,12,10,base,32) != 0)
  {
    check(0,"build_job/job_set_nonce on the PDF template");
    return;
  }
  memcpy(tail,job.tail,sizeof(tail));
  write_nonce(&job,tail,4051364713ull);
  job_hash(&job,tail,hash);
  sha1_to_hex(hash,hex);
  check(strcmp(hex,"f04350e83b1f1bb340ae2c81f7b9b10e00000000") == 0 && (hash[4] & hit_mask(32)) == 0u,
        "PDF: template + counter 004051364713 = f04350e83b1f1bb340ae2c81f7b9b10e00000000, a 32-bit hit");
  u64_t found[4];
  int n = search_scalar(&job,4051364713ull - 5000u,10000u,found,4);
  check(n == 1 && found[0] == 4051364713ull,"PDF: the scalar engine finds exactly that counter in a 10000-counter window");
  apply_counter(&job,4051364713ull,&t);
  check(t.size == fin.size && memcmp(t.data,fin.data,(size_t)t.size) == 0,"PDF: apply_counter() rebuilds deti_4_2_37_final.pdf byte by byte");
  check(odometer_agrees(&job,999999000ull,2000) && odometer_agrees(&job,999999999999ull - 10u,20),
        "PDF odometer = divisions (carry through 9 digits, wrap-around 999999999999 -> 0)");
  free(t.data);
  free(fin.data);
}

// 7. (also used by section 4 for the PNG job, the only one with a CRC): job -> text -> job gives the same job
static void check_job_text(const search_job_t *job,const char *name)
{
  static char text[NET_LINE_MAX];
  static search_job_t back;
  char what[200];
  int ok = job_to_text(job,text,sizeof(text)) == 0 && job_from_text(text,&back) == 0;
  if(ok)
    job_prepare_crc_digits(&back); // NC: the client rebuilds the per-digit CRC tables, they are not sent
  ok = ok && back.n_tail_chunks == job->n_tail_chunks && back.nonce_pos == job->nonce_pos && back.nonce_len == job->nonce_len &&
           back.radix == job->radix && back.zero_bits == job->zero_bits && back.crc_pos == job->crc_pos &&
           (job->crc_pos < 0 || (back.crc_from == job->crc_from && back.crc_init == job->crc_init)) &&
           memcmp(back.midstate,job->midstate,sizeof(job->midstate)) == 0 &&
           memcmp(back.tail,job->tail,(size_t)(16 * job->n_tail_chunks) * sizeof(u32_t)) == 0 &&
           memcmp(back.nonce_base,job->nonce_base,(size_t)job->nonce_len) == 0 &&
           back.crc_fast == job->crc_fast &&
           (!job->crc_fast || (back.crc_const == job->crc_const &&
                               memcmp(back.crc_digit,job->crc_digit,(size_t)(job->nonce_len * job->radix) * sizeof(u32_t)) == 0));
  // the engines only see the job: the same hash for every counter means the client searches exactly like the server
  // (write_nonce once, then the odometer, which has its own CRC update when the per-digit tables are used)
  u32_t t1[MAX_TAIL_CHUNKS * 16],t2[MAX_TAIL_CHUNKS * 16],h1[5],h2[5];
  memcpy(t1,job->tail,sizeof(t1));
  memcpy(t2,back.tail,sizeof(t2));
  write_nonce(job,t1,999999u);
  write_nonce(&back,t2,999999u);
  for(int step = 0;ok && step < 1000;step++)
  {
    next_nonce(job,t1);
    next_nonce(&back,t2);
    job_hash(job,t1,h1);
    job_hash(&back,t2,h2);
    ok = (memcmp(h1,h2,sizeof(h1)) == 0);
  }
  snprintf(what,sizeof(what),"%s: job -> text (%d characters) -> job, same fields%s and same hashes for 1000 counters",
           name,(int)strlen(text),job->crc_fast ? " and CRC tables" : "");
  check(ok,what);
}

static void test_teacher_png(void)
{
  file_buf_t f;
  search_job_t job;
  long p = 8,type_pos = -1,text_end = -1;

  if(load_file("examples/example_frame_001_final.png",&f) != 0)
  {
    check(0,"cannot load the example PNG");
    return;
  }
  while(p + 12 <= f.size) // chunks: 4-byte length, 4-byte type, data, 4-byte CRC (after the 8-byte signature)
  {
    long len = ((long)f.data[p] << 24) | ((long)f.data[p + 1] << 16) | ((long)f.data[p + 2] << 8) | (long)f.data[p + 3];
    if(memcmp(&f.data[p + 4],"tEXt",4) == 0)
    {
      type_pos = p + 4;
      text_end = p + 8 + len;
    }
    p += 12 + len;
  }
  u08_t base[8] = { 0,0,0,0,0,0,0,0 };
  u64_t value = 0;
  for(int i = 0;text_end >= 8 && i < 8;i++)
    value = (value << 8) | f.data[text_end - 8 + i];
  if(text_end < 0 || build_job(&f,text_end - 8,&job) != 0 || job_set_nonce(&job,8,256,base,32) != 0 || job_enable_crc(&f,type_pos,text_end,&job) != 0)
  {
    check(0,"PNG: tEXt chunk / build_job / job_enable_crc");
    free(f.data);
    return;
  }
  u32_t tail[MAX_TAIL_CHUNKS * 16],hash[5];
  char hex[41];
  memcpy(tail,job.tail,sizeof(tail));
  write_nonce(&job,tail,value); // rewrite the current text: nothing may change, so the CRC must come out identical
  job_hash(&job,tail,hash);
  sha1_to_hex(hash,hex);
  check(memcmp(tail,job.tail,sizeof(tail)) == 0 && strcmp(hex,"45f68fdc554bebbe4543626b790ddab100000000") == 0,
        "PNG: rewriting the tEXt text recomputes exactly its CRC; hash stays 45f68fdc554bebbe4543626b790ddab100000000");
  check(job.crc_fast == 0 && odometer_agrees(&job,value - 1000u,2000),"PNG odometer + CRC = divisions + CRC (radix 256: 8 * 256 > 256 table entries, byte-by-byte CRC)");
  check_job_text(&job,"PNG (with CRC), server + clients");
  free(f.data);
}


//
// 5. PPM front-end
//

static const char small_ppm[] = "/tmp/aad_search_tests_small.ppm";

static void test_ppm_front_end(void)
{
  file_buf_t f;
  search_job_t job;
  u08_t data[64];
  int n;

  section("5. PPM front-end");
  // the example: 42 file bytes in the last chunk -> 42-bit nonce, ONE tail chunk
  if(prepare_ppm("examples/example_frame_001.ppm",32,&f,&job) == 0)
  {
    check(job.nonce_len == 42 && job.radix == 2 && job.n_tail_chunks == 1,"example PPM: 42 LSB nonce, 1 tail chunk per attempt");
    check(odometer_agrees(&job,(1ull << 20) - 3000u,6000),"example PPM odometer = divisions (radix 2)");
    // PPB: the 32-bit hit (counter 1150101451, found by scalar and omp) gives a valid image: the teacher's reader
    // accepts it, same size, and only the LSBs of the last nonce_len RGB bytes differ from the original
    static const char out_ppm[] = "/tmp/aad_search_tests_out.ppm";
    u32_t hash[5];
    ppm_t a = { .data = NULL },b = { .data = NULL };
    apply_counter(&job,1150101451ull,&f);
    sha1_buffer(f.data,f.size,hash);
    int ok = hash[4] == 0u && save_file(out_ppm,&f) == 0 &&
             read_ppm_file("examples/example_frame_001.ppm",&a) == 0 && read_ppm_file(out_ppm,&b) == 0 &&
             a.width == b.width && a.height == b.height;
    int changed = 0;
    for(int i = 0;ok && i < a.rgb_size;i++)
      if(a.rgb_data[i] != b.rgb_data[i])
      {
        changed++;
        if((a.rgb_data[i] ^ b.rgb_data[i]) != 1 || i < a.rgb_size - job.nonce_len)
          ok = 0;
      }
    check(ok && changed > 0,"example PPM + counter 1150101451: 32-bit hit, read by the teacher's read_ppm_file, only LSBs of the last 42 bytes changed");
    free(a.data);
    free(b.data);
    unlink(out_ppm);
    free(f.data);
  }
  else
    check(0,"prepare_ppm on the example");
  // a tiny 4x4 image: 11-byte header + 48 RGB bytes = 59 bytes -> 59 > 55, so 40-bit nonce and TWO tail chunks
  n = snprintf((char *)data,sizeof(data),"P6\n4 4\n255\n");
  for(int i = 0;i < 48;i++)
    data[n + i] = pseudo_random_byte();
  if(write_bytes(small_ppm,data,n + 48) == 0 && prepare_ppm(small_ppm,32,&f,&job) == 0)
  {
    check(job.nonce_len == 40 && job.n_tail_chunks == 2,"4x4 PPM (59 bytes): 40 LSB nonce, 2 tail chunks per attempt");
    free(f.data);
  }
  else
    check(0,"prepare_ppm on the 4x4 image");
  // bad files must be rejected (silently here: the error messages are expected)
  int quiet = quiet_begin();
  int rejected = (prepare_ppm("examples/deti_4_2_37_final.pdf",32,&f,&job) != 0);
  data[1] = '5'; // "P5" (grey-scale) is not supported
  rejected = rejected && write_bytes("/tmp/aad_search_tests_bad.ppm",data,n + 48) == 0 && prepare_ppm("/tmp/aad_search_tests_bad.ppm",32,&f,&job) != 0;
  data[1] = '6'; // right header but one byte missing
  rejected = rejected && write_bytes("/tmp/aad_search_tests_bad.ppm",data,n + 47) == 0 && prepare_ppm("/tmp/aad_search_tests_bad.ppm",32,&f,&job) != 0;
  data[n - 1] = ' '; // PPA: a space instead of the '\n' after 255 (the teacher's reader rejects it too)
  rejected = rejected && write_bytes("/tmp/aad_search_tests_bad.ppm",data,n + 48) == 0 && prepare_ppm("/tmp/aad_search_tests_bad.ppm",32,&f,&job) != 0;
  data[n - 1] = '\n';
  quiet_end(quiet);
  unlink("/tmp/aad_search_tests_bad.ppm");
  check(rejected,"rejects a PDF, a P5 file, a truncated P6 file and a space instead of the new line after 255");
}


//
// 5b. PDF front-end (Group 1)
//

static const char pdf_end[] = "startxref\n8179\n%%EOF\n";

static void test_pdf_front_end(void)
{
  file_buf_t f,orig,fin;
  search_job_t job;
  u32_t tail[MAX_TAIL_CHUNKS * 16],h1[5],h2[5];
  u08_t data[200];
  long n;

  section("5b. PDF front-end");
  if(load_file("examples/deti_4_2_37_original.pdf",&orig) != 0 || load_file("examples/deti_4_2_37_final.pdf",&fin) != 0)
  {
    check(0,"cannot load the example PDFs");
    return;
  }
  // the teacher's original: 14 bytes inserted before startxref, exactly like the teacher's template
  if(prepare_pdf("examples/deti_4_2_37_original.pdf",32,&f,&job) == 0)
  {
    long digits = job.tail_file_offset + job.nonce_pos,end = (long)strlen(pdf_end);
    check(f.size == orig.size + 14 && digits == 8592 && job.n_tail_chunks == 1 && job.nonce_len == 12 && job.radix == 10 &&
          memcmp(f.data,orig.data,8591) == 0 && memcmp(&f.data[f.size - end],pdf_end,(size_t)end) == 0,
          "original PDF: \"%000000000000\\n\" inserted before startxref (14 bytes, no filler), 1 tail chunk, rest unchanged");
    apply_counter(&job,4051364713ull,&f);
    check(f.size == fin.size && memcmp(f.data,fin.data,(size_t)f.size) == 0,
          "original PDF + counter 004051364713 = deti_4_2_37_final.pdf byte by byte");
    free(f.data);
  }
  else
    check(0,"prepare_pdf on the original PDF");
  // the teacher's template: the existing %NNNNNNNNNNNN comment is reused, nothing inserted
  if(prepare_pdf("examples/deti_4_2_37_template.pdf",32,&f,&job) == 0)
  {
    check(f.size == fin.size && job.tail_file_offset + job.nonce_pos == 8592,"template PDF: existing comment reused (size unchanged, same digits)");
    free(f.data);
  }
  else
    check(0,"prepare_pdf on the template PDF");
  // a small PDF where startxref is badly aligned: filler spaces must bring the tail back to 1 chunk
  memset(data,'x',sizeof(data));
  memcpy(data,"%PDF-1.4\n",9);
  data[102] = '\n';
  n = 103 + snprintf((char *)&data[103],sizeof(data) - 103,"startxref\n123\n%%%%EOF\n");
  if(write_bytes("/tmp/aad_search_tests.pdf",data,n) == 0 && prepare_pdf("/tmp/aad_search_tests.pdf",32,&f,&job) == 0)
  {
    long digits = job.tail_file_offset + job.nonce_pos;
    int filler = (int)(digits - 104);
    memcpy(tail,job.tail,sizeof(tail));
    write_nonce(&job,tail,123456789u);
    job_hash(&job,tail,h1);
    apply_counter(&job,123456789u,&f);
    sha1_buffer(f.data,f.size,h2);
    check(filler > 0 && job.n_tail_chunks == 1 && f.data[103] == '%' && f.data[104] == ' ' && memcmp(&f.data[digits],"000123456789\nstartxref\n",23) == 0 &&
          memcmp(h1,h2,sizeof(h1)) == 0,"badly aligned PDF: filler spaces give 1 tail chunk; midstate + tail = full SHA1 of the modified file");
    free(f.data);
  }
  else
    check(0,"prepare_pdf on a small PDF");
  // bad files must be rejected
  int quiet = quiet_begin();
  int rejected = (prepare_pdf("examples/example_frame_001.ppm",32,&f,&job) != 0);
  rejected = rejected && write_bytes("/tmp/aad_search_tests.pdf",(const u08_t *)"%PDF-1.4\nno xref here\n",22) == 0 &&
             prepare_pdf("/tmp/aad_search_tests.pdf",32,&f,&job) != 0;
  quiet_end(quiet);
  unlink("/tmp/aad_search_tests.pdf");
  check(rejected,"rejects a PPM and a PDF without startxref");
  free(orig.data);
  free(fin.data);
}


//
// 5c. PNG front-end (Group 2)
//

// png_chunks_ok(): signature, every chunk fits, every CRC is good, last chunk is an empty IEND (what parse_png checks)
static int png_chunks_ok(const file_buf_t *f)
{
  long p = 8;
  if(f->size < 20 || memcmp(f->data,"\x89PNG\r\n\x1a\n",8) != 0)
    return 0;
  while(p + 12 <= f->size)
  {
    long len = (long)png_get_u32(&f->data[p]);
    if(len > f->size - p - 12 || png_get_u32(&f->data[p + 8 + len]) != compute_png_crc((const char *)&f->data[p + 4],(int)(len + 4)))
      return 0;
    if(memcmp(&f->data[p + 4],"IEND",4) == 0)
      return len == 0 && p + 12 == f->size;
    p += 12 + len;
  }
  return 0;
}

// crc_tables_agree(): J2 per-digit CRC tables give exactly the same tail (CRC bytes included) as the byte-by-byte loop
static int crc_tables_agree(const search_job_t *job,u64_t start,int steps)
{
  static search_job_t slow;
  u32_t t1[MAX_TAIL_CHUNKS * 16],t2[MAX_TAIL_CHUNKS * 16];

  slow = *job;
  slow.crc_fast = 0;
  for(int s = 0;s < steps;s++)
  {
    u64_t counter = start + (u64_t)s * 7919u; // big steps: every digit position changes many times
    memcpy(t1,job->tail,sizeof(t1));
    memcpy(t2,job->tail,sizeof(t2));
    write_nonce(job,t1,counter);
    write_nonce(&slow,t2,counter);
    if(memcmp(t1,t2,sizeof(t1)) != 0)
      return 0;
  }
  return job->crc_fast == 1;
}

static void test_png_front_end(void)
{
  static const char tmp_png[] = "/tmp/aad_search_tests.png";
  file_buf_t f,orig,fin;
  search_job_t job;
  u32_t tail[MAX_TAIL_CHUNKS * 16],h1[5],h2[5];
  char hex[41];

  section("5c. PNG front-end");
  if(load_file("examples/example_frame_001_original.png",&orig) != 0 || load_file("examples/example_frame_001_final.png",&fin) != 0)
  {
    check(0,"cannot load the example PNGs");
    return;
  }
  // the teacher's original: a new chunk before IEND, filler '0's for 1 tail chunk, good CRCs for any counter
  if(prepare_png("examples/example_frame_001_original.png",32,&f,&job) == 0)
  {
    long digits = job.tail_file_offset + job.nonce_pos,iend = orig.size - 12;
    int filler = (int)(digits - iend - 16);
    check(job.n_tail_chunks == 1 && job.nonce_len == 12 && job.radix == 10 && digits % 64 == 27 && filler >= 0 &&
          f.size == orig.size + 12 + 8 + filler + 12 && memcmp(f.data,orig.data,(size_t)iend) == 0 &&
          memcmp(&f.data[iend + 4],"tEXtcounter",12) == 0 && memcmp(&f.data[f.size - 12],&orig.data[iend],12) == 0,
          "original PNG: \"counter\" tEXt chunk inserted before IEND, digits at byte 27 of the tail chunk (latest for 1 chunk), rest unchanged");
    memcpy(tail,job.tail,sizeof(tail));
    write_nonce(&job,tail,987654321u);
    job_hash(&job,tail,h1);
    apply_counter(&job,987654321u,&f);
    sha1_buffer(f.data,f.size,h2);
    check(png_chunks_ok(&f) && memcmp(&f.data[digits],"000987654321",12) == 0 && memcmp(h1,h2,sizeof(h1)) == 0,
          "original PNG + counter 987654321: every chunk CRC good; midstate + tail = full SHA1 of the modified file");
    check(odometer_agrees(&job,999999990000ull,20000),"PNG odometer + CRC = divisions + CRC (radix 10, wrap-around)");
    check(crc_tables_agree(&job,0u,100000),"PNG CRC per-digit tables (J2) = byte-by-byte CRC, 100000 counters");
    free(f.data);
  }
  else
    check(0,"prepare_png on the original PNG");
  // forced F = 0: exactly the teacher's layout, so counter 57645419 rebuilds the teacher's final PNG
  f.size = orig.size;
  f.data = (u08_t *)malloc((size_t)orig.size + FILE_EXTRA_BYTES);
  memcpy(f.data,orig.data,(size_t)orig.size);
  if(png_setup("original",32,0,&f,&job) == 0)
  {
    apply_counter(&job,57645419u,&f);
    check(f.size == fin.size && memcmp(f.data,fin.data,(size_t)f.size) == 0,
          "original PNG without filler + counter 000057645419 = example_frame_001_final.png byte by byte");
  }
  else
    check(0,"png_setup with filler 0");
  free(f.data);
  // the teacher's final PNG: the existing chunk is reused, and its current digits give the teacher's hash
  if(prepare_png("examples/example_frame_001_final.png",32,&f,&job) == 0)
  {
    memcpy(tail,job.tail,sizeof(tail));
    write_nonce(&job,tail,57645419u);
    job_hash(&job,tail,h1);
    sha1_to_hex(h1,hex);
    check(f.size == fin.size && memcmp(tail,job.tail,sizeof(tail)) == 0 && strcmp(hex,"45f68fdc554bebbe4543626b790ddab100000000") == 0,
          "final PNG: existing \"counter\" chunk reused (size unchanged); counter 57645419 gives the teacher's hash");
    // J2 general case: a nonce with constant CRC-covered bytes AFTER it (the first 6 of the 12 digits)
    search_job_t six;
    u08_t base6[6] = { '0','0','0','0','0','0' };
    long digits = job.tail_file_offset + job.nonce_pos,crc_at = job.tail_file_offset + job.crc_pos;
    if(build_job(&f,digits,&six) == 0 && job_set_nonce(&six,6,10,base6,32) == 0 && job_enable_crc(&f,digits - 12,crc_at,&six) == 0)
      check(crc_tables_agree(&six,0u,2000),"PNG CRC tables (J2) with constant bytes between the nonce and the CRC = byte-by-byte CRC");
    else
      check(0,"6-digit PNG job");
    free(f.data);
  }
  else
    check(0,"prepare_png on the final PNG");
  // PNA for every alignment: a minimal PNG (one chunk of 0..63 data bytes + IEND) always gives digits at byte 27, 1 chunk
  {
    int all = 1;
    u08_t data[8 + 12 + 63 + 12];
    for(int len = 0;len < 64 && all;len++)
    {
      long n = 0;
      memcpy(data,"\x89PNG\r\n\x1a\n",8);
      n = 8;
      png_put_u32(&data[n],(u32_t)len);
      memcpy(&data[n + 4],"abCd",4);
      memset(&data[n + 8],0,(size_t)len + 4);
      n += 12 + len;
      png_put_u32(&data[n],0u);
      memcpy(&data[n + 4],"IEND",4);
      png_put_u32(&data[n + 8],compute_png_crc("IEND",4));
      n += 12;
      all = (write_bytes(tmp_png,data,n) == 0 && prepare_png(tmp_png,32,&f,&job) == 0);
      if(all)
      {
        all = ((job.tail_file_offset + job.nonce_pos) % 64 == 27 && job.n_tail_chunks == 1);
        free(f.data);
      }
    }
    check(all,"PNG: for all 64 alignments of the end of the file, digits at byte 27 and 1 tail chunk");
  }
  // bad files must be rejected
  int quiet = quiet_begin();
  int rejected = (prepare_png("examples/example_frame_001.ppm",32,&f,&job) != 0);
  rejected = rejected && write_bytes(tmp_png,orig.data,orig.size - 6) == 0 && prepare_png(tmp_png,32,&f,&job) != 0; // truncated IEND
  quiet_end(quiet);
  unlink(tmp_png);
  check(rejected,"rejects a PPM and a truncated PNG");
  free(orig.data);
  free(fin.data);
}


//
// 5d. GZIP front-end (Group 2, extra file type)
//

#ifndef __EMSCRIPTEN__ // WebAssembly cannot run other programs (the check that uses it is skipped there)
// gzip_ok(): the real gzip program accepts the file AND decompresses it to exactly the bytes of original (GZC)
// (gzip -dc, not zcat: on macOS zcat FILE looks for FILE.Z)
static int gzip_ok(const char *file_name,const char *original)
{
  char command[700];
  snprintf(command,sizeof(command),"gzip -t '%s' 2>/dev/null && gzip -dc '%s' 2>/dev/null | cmp -s - '%s'",file_name,file_name,original);
  return system(command) == 0;
}
#endif

static void test_gzip_front_end(void)
{
  static const char gz[] = "examples/example_frame_001.ppm.gz",ppm[] = "examples/example_frame_001.ppm";
  static const char tmp_gz[] = "/tmp/aad_search_tests.gz";
  static const u08_t member_end[11] = { 0,0x03,0,0,0,0,0,0,0,0,0 };
  file_buf_t f,orig;
  search_job_t job;
  u32_t tail[MAX_TAIL_CHUNKS * 16],h1[5],h2[5];

  section("5d. GZIP front-end");
  if(load_file(gz,&orig) != 0)
  {
    check(0,"cannot load the example gzip file (make it with: gzip -nk examples/example_frame_001.ppm)");
    return;
  }
  // a new empty member is appended; the original bytes are untouched
  if(prepare_gzip(gz,32,&f,&job) == 0)
  {
    long digits = job.tail_file_offset + job.nonce_pos;
    int filler = (int)(digits - orig.size - 10);
    check(job.n_tail_chunks == 1 && job.nonce_len == 12 && job.radix == 10 && job.crc_pos < 0 && digits % 64 == 32 &&
          filler >= 0 && filler < 64 && f.size == orig.size + 10 + filler + 12 + 11 && memcmp(f.data,orig.data,(size_t)orig.size) == 0 &&
          memcmp(&f.data[orig.size],"\x1f\x8b\x08\x10\0\0\0\0\0\xff",10) == 0 && memcmp(&f.data[f.size - 11],member_end,11) == 0,
          "gzip: empty member appended (comment = nonce, 03 00, zero CRC and size), digits at byte 32 of the tail chunk (latest for 1 chunk), no CRC");
    memcpy(tail,job.tail,sizeof(tail));
    write_nonce(&job,tail,1765412153u);
    job_hash(&job,tail,h1);
    apply_counter(&job,1765412153u,&f);
    sha1_buffer(f.data,f.size,h2);
    check(memcmp(&f.data[digits],"001765412153",12) == 0 && memcmp(h1,h2,sizeof(h1)) == 0,
          "gzip + counter 1765412153: midstate + tail = full SHA1 of the modified file");
    check(odometer_agrees(&job,999999990000ull,20000),"gzip odometer = divisions (radix 10, wrap-around)");
#ifdef __EMSCRIPTEN__
    // the modified file is still written: the next checks read it back
    check(write_bytes(tmp_gz,f.data,f.size) == 0,"the modified gzip file is written");
    printf("  [skip] gzip -t / gzip -dc on the modified file (WebAssembly cannot run other programs)\n");
#else
    check(write_bytes(tmp_gz,f.data,f.size) == 0 && gzip_ok(tmp_gz,ppm),
          "gzip -t accepts the modified file and gzip -dc gives exactly the original PPM");
#endif
    free(f.data);
    // the modified file again: our member is reused, nothing is appended
    if(prepare_gzip(tmp_gz,32,&f,&job) == 0)
    {
      check(f.size == orig.size + 10 + filler + 12 + 11 && job.tail_file_offset + job.nonce_pos == digits,
            "gzip with our member already at the end: member reused (size unchanged, same digits)");
      free(f.data);
    }
    else
      check(0,"prepare_gzip on the modified gzip file");
  }
  else
    check(0,"prepare_gzip on the example gzip file");
  // GZA for every alignment: magic + 15..78 bytes always gives digits at byte 32, 1 chunk (only the magic is checked)
  {
    int all = 1;
    u08_t data[3 + 15 + 63];
    memset(data,0,sizeof(data));
    data[0] = 0x1F;
    data[1] = 0x8B;
    data[2] = 0x08;
    for(int k = 0;k < 64 && all;k++)
    {
      all = (write_bytes(tmp_gz,data,18 + k) == 0 && prepare_gzip(tmp_gz,32,&f,&job) == 0);
      if(all)
      {
        all = ((job.tail_file_offset + job.nonce_pos) % 64 == 32 && job.n_tail_chunks == 1);
        free(f.data);
      }
    }
    check(all,"gzip: for all 64 alignments of the end of the file, digits at byte 32 and 1 tail chunk");
  }
  // bad files must be rejected
  int quiet = quiet_begin();
  int rejected = (prepare_gzip(ppm,32,&f,&job) != 0);
  rejected = rejected && write_bytes(tmp_gz,orig.data,10) == 0 && prepare_gzip(tmp_gz,32,&f,&job) != 0; // too short
  quiet_end(quiet);
  unlink(tmp_gz);
  check(rejected,"rejects a PPM and a 10-byte gzip file");
  free(orig.data);
}


//
// 6. engines (R1)
//

static int compare_u64(const void *a,const void *b)
{
  u64_t x = *(const u64_t *)a,y = *(const u64_t *)b;
  return (x > y) - (x < y);
}

static void test_engines_on(const char *file_name)
{
  enum { MAX_HITS = 256 };
  static u64_t ref[MAX_HITS],got[MAX_HITS];
  const u64_t first = 12345u,count = 1u << 21;
  file_buf_t f;
  search_job_t job;
  char what[300];

  if(prepare_file(file_name,16,&f,&job) != 0)
  {
    check(0,file_name);
    return;
  }
  int n_ref = search_scalar(&job,first,count,ref,MAX_HITS);
  int all_real = (n_ref > 0 && n_ref <= MAX_HITS);
  for(int i = 0;i < n_ref && all_real;i++)
  { // full, independent check of every hit: modified file -> sha1_buffer()
    file_buf_t g = { (u08_t *)malloc((size_t)f.size),f.size };
    u32_t hash[5];
    memcpy(g.data,f.data,(size_t)f.size);
    apply_counter(&job,ref[i],&g);
    sha1_buffer(g.data,g.size,hash);
    all_real = ((hash[4] & 0xFFFFu) == 0u);
    free(g.data);
  }
  snprintf(what,sizeof(what),"scalar on %s (%d tail chunk%s): %d hits in %llu counters (~%.0f expected), each one verified with a full SHA1",
           file_name,job.n_tail_chunks,(job.n_tail_chunks == 1) ? "" : "s",n_ref,(unsigned long long)count,(double)count / 65536.0);
  check(all_real,what);
  // ST: the edges of a range --- for 4 of the hits above, every engine searches a range that STARTS exactly at the hit and
  // one that ENDS exactly at it, and must find it both times (an engine that skips the first or the last counter of its
  // range, of a SIMD lane or of a GPU thread is caught every time, not only when a hit happens to fall there)
  if(n_ref >= 4)
  {
    const u64_t edge_count = 10007u; // prime: not a multiple of any lane count; < 12345, so h - edge_count + 1 > 0
    u64_t edge[4] = { ref[0],ref[n_ref / 3],ref[2 * n_ref / 3],ref[n_ref - 1] };
    for(int e = 0;e < N_ENGINES;e++)
    {
      int ok = 1;
      for(int i = 0;i < 4 && ok;i++)
        for(int at_end = 0;at_end < 2 && ok;at_end++)
        {
          u64_t start = at_end ? edge[i] - edge_count + 1u : edge[i];
          int n = engines[e].fn(&job,start,edge_count,got,MAX_HITS),found = 0;
          for(int k = 0;k < n && k < MAX_HITS;k++)
            found |= (got[k] == edge[i]);
          ok = found;
        }
      snprintf(what,sizeof(what),"%s on %s: finds a hit at the first and at the last counter of a range (4 hits x 2)",
               engines[e].name,file_name);
      check(ok,what);
    }
  }
  for(int e = 0;e < N_ENGINES;e++)
  {
    if(engines[e].fn == search_scalar)
      continue;
    memset(got,0,sizeof(got));
    int n = engines[e].fn(&job,first,count,got,MAX_HITS);
    // same SET of hits: sort first, because SIMD lanes / GPU threads find hits out of order
    if(n == n_ref)
    {
      qsort(ref,(size_t)n,sizeof(u64_t),compare_u64);
      qsort(got,(size_t)n,sizeof(u64_t),compare_u64);
    }
    snprintf(what,sizeof(what),"%s on %s: exactly the same %d hits as scalar (any order)",engines[e].name,file_name,n_ref);
    check(n == n_ref && memcmp(got,ref,(size_t)n * sizeof(u64_t)) == 0,what);
  }
  // an awkward range: count is not a multiple of 4, 8 or 16, so SIMD engines also use their leftover path
  const u64_t odd_first = 777u,odd_count = 1000003u;
  int n_odd = search_scalar(&job,odd_first,odd_count,ref,MAX_HITS);
  qsort(ref,(size_t)n_odd,sizeof(u64_t),compare_u64);
  for(int e = 0;e < N_ENGINES;e++)
  {
    if(engines[e].fn == search_scalar)
      continue;
    memset(got,0,sizeof(got));
    int n = engines[e].fn(&job,odd_first,odd_count,got,MAX_HITS);
    if(n == n_odd)
      qsort(got,(size_t)n,sizeof(u64_t),compare_u64);
    snprintf(what,sizeof(what),"%s on %s: same %d hits as scalar on %llu counters from %llu (not a multiple of the lanes)",
             engines[e].name,file_name,n_odd,(unsigned long long)odd_count,(unsigned long long)odd_first);
    check(n_odd > 0 && n == n_odd && memcmp(got,ref,(size_t)n * sizeof(u64_t)) == 0,what);
  }
  free(f.data);
}

// 6b. an engine range that crosses a point where higher digits change (the SHA1 instruction engines precompute rounds per piece of counters,
//     CUDA per thread): every engine must still find exactly the hits of the scalar engine
static void test_engines_around(const char *file_name,u64_t first,u64_t count)
{
  enum { MAX_HITS = 256 };
  static u64_t ref[MAX_HITS],got[MAX_HITS];
  file_buf_t f;
  search_job_t job;
  char what[300];

  if(prepare_file(file_name,16,&f,&job) != 0)
  {
    check(0,file_name);
    return;
  }
  int n_ref = search_scalar(&job,first,count,ref,MAX_HITS);
  qsort(ref,(size_t)n_ref,sizeof(u64_t),compare_u64);
  for(int e = 0;e < N_ENGINES;e++)
  {
    if(engines[e].fn == search_scalar)
      continue;
    memset(got,0,sizeof(got));
    int n = engines[e].fn(&job,first,count,got,MAX_HITS);
    if(n == n_ref)
      qsort(got,(size_t)n,sizeof(u64_t),compare_u64);
    snprintf(what,sizeof(what),"%s on %s: same %d hits as scalar on %llu counters from %llu (across a digit carry)",
             engines[e].name,file_name,n_ref,(unsigned long long)count,(unsigned long long)first);
    check(n_ref > 0 && n == n_ref && memcmp(got,ref,(size_t)n * sizeof(u64_t)) == 0,what);
  }
  free(f.data);
}

#ifdef AAD_HW_SHA
// 6c. the SHA1 instruction core (x86 SHA-NI or ARM): hwsha_update() = sha1_update() for random states and chunks; fast path used where expected
static void test_hwsha_core(void)
{
  int ok = 1,whole;
  file_buf_t f;
  search_job_t job;

  for(int k = 0;k < 10000 && ok;k++)
  {
    u32_t chunk[16],h1[5],h2[5];
    for(int i = 0;i < 16;i++)
      chunk[i] = ((u32_t)pseudo_random_byte() << 24) | ((u32_t)pseudo_random_byte() << 16) | ((u32_t)pseudo_random_byte() << 8) | pseudo_random_byte();
    for(int i = 0;i < 5;i++)
      h1[i] = h2[i] = ((u32_t)pseudo_random_byte() << 24) | ((u32_t)pseudo_random_byte() << 16) | ((u32_t)pseudo_random_byte() << 8) | pseudo_random_byte();
    sha1_update(chunk,h1);
    hwsha_update(chunk,h2);
    ok = (memcmp(h1,h2,sizeof(h1)) == 0);
  }
  check(ok,"SHA1 instructions: hwsha_update() = sha1_update() for 10000 random states and chunks");
  ok = 1;
  if(prepare_file("examples/example_frame_001_original.png",32,&f,&job) == 0)
  {
    ok = ok && hwsha_piece(&job,&whole) == 10000000u && !whole; // digits at 27..38: 7 digits at offset >= 32
    free(f.data);
  }
  if(prepare_file("examples/example_frame_001.ppm.gz",32,&f,&job) == 0)
  {
    ok = ok && hwsha_piece(&job,&whole) != 0 && whole;          // digits at 32..43: words 0-7 never change
    free(f.data);
  }
  if(prepare_file(small_ppm,32,&f,&job) == 0)
  {
    ok = ok && hwsha_piece(&job,&whole) == 0;                   // 2 tail chunks: generic engine (SD)
    free(f.data);
  }
  check(ok,"SHA1 instructions: fast path for PNG (pieces of 10^7 counters) and GZIP (whole range); generic for a 2-chunk PPM");
}
#endif

static void test_engines(void)
{
  char what[100];

  snprintf(what,sizeof(what),"6. engines (%d registered), 16 zero bits",N_ENGINES);
  section(what);
  test_engines_on("examples/example_frame_001.ppm");
  test_engines_on(small_ppm);
  test_engines_on("examples/deti_4_2_37_original.pdf");
  test_engines_on("examples/example_frame_001_original.png");
  test_engines_on("examples/example_frame_001.ppm.gz");
  test_engines_around("examples/example_frame_001_original.png",10000000u - 100001u,600003u);
  test_engines_around("examples/deti_4_2_37_original.pdf",10000000u - 100001u,600003u);
#ifdef AAD_HW_SHA
  test_hwsha_core();
#endif
  if(N_ENGINES == 1)
    printf("  (only the scalar engine is registered: add engines to aad_engines.h and they are compared here automatically)\n");
}


//
// 7. server + clients: the job as text
//

static void test_job_text(void)
{
  static const char *files[] = { "examples/example_frame_001.ppm",small_ppm,"examples/deti_4_2_37_original.pdf",
                                 "examples/example_frame_001_original.png","examples/example_frame_001.ppm.gz" };
  static char text[NET_LINE_MAX],bad[NET_LINE_MAX];
  file_buf_t f;
  search_job_t job,back;

  section("7. server + clients: the job as text (SVC)");
  for(int i = 0;i < 5;i++)
    if(prepare_file(files[i],32,&f,&job) == 0)
    {
      check_job_text(&job,files[i]);
      free(f.data);
    }
    else
      check(0,files[i]);
  // a line from the network may be anything: wrong values and cut lines must be rejected, not used
  if(prepare_file("examples/example_frame_001.ppm",32,&f,&job) != 0 || job_to_text(&job,text,sizeof(text)) != 0)
  {
    check(0,"job_to_text on the example PPM");
    return;
  }
  free(f.data);
  int rejected = 1;
  snprintf(bad,sizeof(bad),"JOB 5%s",text + 5);                      // 5 tail chunks (at most 4)
  rejected = rejected && job_from_text(bad,&back) != 0;
  snprintf(bad,sizeof(bad),"%.*s",(int)strlen(text) - 1,text);       // last nonce digit missing
  rejected = rejected && job_from_text(bad,&back) != 0;
  snprintf(bad,sizeof(bad),"%s00",text);                             // one byte too many
  rejected = rejected && job_from_text(bad,&back) != 0;
  snprintf(bad,sizeof(bad),"%.*s",(int)(strchr(text + 4,' ') - text) + 40,text); // cut in the middle of the words
  rejected = rejected && job_from_text(bad,&back) != 0;
  check(rejected,"bad JOB lines are rejected (5 tail chunks, cut lines, an extra byte)");
}

int main(void)
{
  if(access("examples/deti_4_2_37_template.pdf",R_OK) != 0)
  {
    fprintf(stderr,"run this program from the AAD_A1 folder (it needs examples/)\n");
    return 1;
  }
  test_sha1();
  test_midstate();
  test_nonce_helpers();
  section("4. the teacher's examples");
  test_teacher_pdf();
  test_teacher_png();
  test_ppm_front_end();
  test_pdf_front_end();
  test_png_front_end();
  test_gzip_front_end();
  test_engines();
  test_job_text();
  unlink(small_ppm);
  if(n_failed == 0)
    printf("ALL %d CHECKS PASSED\n",n_checks);
  else
    printf("%d OF %d CHECKS FAILED\n",n_failed,n_checks);
  return n_failed != 0;
}
