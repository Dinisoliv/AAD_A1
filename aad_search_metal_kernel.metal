//
// AAD_A1 --- Metal engine kernels (Group 1, "other framework"): the search on an Apple GPU
//
// MTA: compiled at run time by aad_engine_metal.m (newLibraryWithSource), so no Xcode / offline metal compiler is needed
// MTC: the host puts aad_data_types.h and aad_sha1.h (the teacher's SHA1_UPDATE macro) in front of this text, because the
//      run-time compiler cannot follow #include of our files
// MTB: Metal requires an address space on every pointer (thread, constant, device), so the helpers of aad_search.h cannot
//      be included as they are; they are copied here with the address spaces added (same code, same names); the job
//      layout is checked against the C struct when the engine starts (metal_layout_kernel)
// MTE: the generic kernel, like search_cuda_kernel (CUDA step 2): any file type, PNG CRC included
//
//   thread n searches the counters first + n*per_thread ... (at most per_thread of them, only those < first + count):
//   write_nonce() once, then next_nonce() (odometer); a hit is stored with an atomic counter, only the first
//   METAL_MAX_HITS are stored but all of them are counted
//

#include <metal_stdlib>
using namespace metal;

#define MAX_TAIL_CHUNKS      4   // same values as aad_search.h (the layout check catches a difference)
#define MAX_NONCE_LEN       64
#define MAX_CRC_DIGIT_TABLE 256
#define METAL_MAX_HITS      256  // same value as aad_engine_metal.h

// copy of search_job_t (aad_search.h)
typedef struct
{
  u32_t midstate[5];
  u32_t tail[MAX_TAIL_CHUNKS * 16];
  int n_tail_chunks;
  long tail_file_offset;
  int tail_file_size;
  int nonce_pos;
  int nonce_len;
  int radix;
  u08_t nonce_base[MAX_NONCE_LEN];
  int zero_bits;
  int crc_pos;
  int crc_from;
  u32_t crc_init;
  int crc_fast;
  u32_t crc_const;
  u32_t crc_digit[MAX_CRC_DIGIT_TABLE];
}
search_job_t;

typedef struct
{
  u64_t first;      // first counter of this launch
  u64_t count;      // number of counters of this launch
  u32_t per_thread; // counters per GPU thread
}
metal_params_t;


//
// the helpers of aad_search.h, with address spaces (thread: the tail of one GPU thread; constant: the job, the CRC table)
//

static void tail_set_byte(thread u32_t *tail,int pos,u32_t value)
{
  int shift = 8 * (3 - (pos & 3));
  tail[pos >> 2] = (tail[pos >> 2] & ~(0xFFu << shift)) | ((value & 0xFFu) << shift);
}

static u32_t tail_get_byte(const thread u32_t *tail,int pos)
{
  return (tail[pos >> 2] >> (8 * (3 - (pos & 3)))) & 0xFFu;
}

static u32_t hit_mask(int zero_bits)
{
  return (zero_bits >= 32) ? 0xFFFFFFFFu : ((1u << zero_bits) - 1u);
}

static void update_tail_crc(constant search_job_t *job,constant u32_t *crc_table,thread u32_t *tail)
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
      crc = crc_table[(crc ^ tail_get_byte(tail,p)) & 0xFFu] ^ (crc >> 8);
    crc ^= 0xFFFFFFFFu;
  }
  tail_set_byte(tail,job->crc_pos + 0,crc >> 24);
  tail_set_byte(tail,job->crc_pos + 1,crc >> 16);
  tail_set_byte(tail,job->crc_pos + 2,crc >>  8);
  tail_set_byte(tail,job->crc_pos + 3,crc      );
}

static void write_nonce(constant search_job_t *job,constant u32_t *crc_table,thread u32_t *tail,u64_t counter)
{
  u64_t radix = (u64_t)job->radix;
  for(int i = job->nonce_len - 1;i >= 0;i--)
  {
    tail_set_byte(tail,job->nonce_pos + i,(u32_t)job->nonce_base[i] + (u32_t)(counter % radix));
    counter /= radix;
  }
  update_tail_crc(job,crc_table,tail);
}

static void next_nonce(constant search_job_t *job,constant u32_t *crc_table,thread u32_t *tail)
{
  u32_t delta = 0u;
  for(int i = job->nonce_len - 1;i >= 0;i--)
  {
    int pos = job->nonce_pos + i;
    u32_t digit = tail_get_byte(tail,pos) - (u32_t)job->nonce_base[i] + 1u;
    if(digit < (u32_t)job->radix)
    {
      tail_set_byte(tail,pos,(u32_t)job->nonce_base[i] + digit);
      if(job->crc_fast)
        delta ^= job->crc_digit[i * job->radix + (int)digit - 1] ^ job->crc_digit[i * job->radix + (int)digit];
      break;
    }
    tail_set_byte(tail,pos,(u32_t)job->nonce_base[i]);
    if(job->crc_fast)
      delta ^= job->crc_digit[i * job->radix + job->radix - 1] ^ job->crc_digit[i * job->radix];
  }
  if(job->crc_pos < 0)
    return;
  if(!job->crc_fast)
  {
    update_tail_crc(job,crc_table,tail);
    return;
  }
  for(int k = 0;k < 4;k++)
    tail_set_byte(tail,job->crc_pos + k,tail_get_byte(tail,job->crc_pos + k) ^ (delta >> (24 - 8 * k)));
}

// SHA1_UPDATE (the teacher's aad_sha1.h) for one chunk, like sha1_update() in aad_sha1_cpu.h
static void sha1_update_metal(const thread u32_t *chunk_data,thread u32_t *hash)
{
# define T                u32_t
# define C(c)             (c)
# define ROTATE(x,n)      rotate((x),(u32_t)(n))
# define CHUNK_DATA(idx)  chunk_data[idx]
# define HASH(idx)        hash[idx]
  SHA1_UPDATE();
# undef T
# undef C
# undef ROTATE
# undef CHUNK_DATA
# undef HASH
}


//
// layout check (MTB): the size and the offset of every field of search_job_t as seen by Metal; the host compares them
// with offsetof() in C and refuses to run if they differ
//

kernel void metal_layout_kernel(device u32_t *out [[buffer(0)]])
{
  out[0]  = (u32_t)sizeof(search_job_t);
  out[1]  = (u32_t)__builtin_offsetof(search_job_t,tail);
  out[2]  = (u32_t)__builtin_offsetof(search_job_t,n_tail_chunks);
  out[3]  = (u32_t)__builtin_offsetof(search_job_t,tail_file_offset);
  out[4]  = (u32_t)__builtin_offsetof(search_job_t,tail_file_size);
  out[5]  = (u32_t)__builtin_offsetof(search_job_t,nonce_pos);
  out[6]  = (u32_t)__builtin_offsetof(search_job_t,nonce_len);
  out[7]  = (u32_t)__builtin_offsetof(search_job_t,radix);
  out[8]  = (u32_t)__builtin_offsetof(search_job_t,nonce_base);
  out[9]  = (u32_t)__builtin_offsetof(search_job_t,zero_bits);
  out[10] = (u32_t)__builtin_offsetof(search_job_t,crc_pos);
  out[11] = (u32_t)__builtin_offsetof(search_job_t,crc_from);
  out[12] = (u32_t)__builtin_offsetof(search_job_t,crc_init);
  out[13] = (u32_t)__builtin_offsetof(search_job_t,crc_fast);
  out[14] = (u32_t)__builtin_offsetof(search_job_t,crc_const);
  out[15] = (u32_t)__builtin_offsetof(search_job_t,crc_digit);
  out[16] = (u32_t)sizeof(metal_params_t);
  out[17] = (u32_t)__builtin_offsetof(metal_params_t,per_thread);
}


//
// the search (MTE: generic, like search_cuda_kernel)
//

kernel void metal_search_kernel(constant search_job_t *job       [[buffer(0)]],
                                constant u32_t *crc_table        [[buffer(1)]],
                                constant metal_params_t *params  [[buffer(2)]],
                                device atomic_uint *n_hits       [[buffer(3)]],
                                device u64_t *hits               [[buffer(4)]],
                                uint n                           [[thread_position_in_grid]])
{
  u64_t start = (u64_t)n * (u64_t)params->per_thread,end;
  u32_t tail[MAX_TAIL_CHUNKS * 16],hash[5],mask = hit_mask(job->zero_bits);

  if(start >= params->count)
    return; // the last threadgroup may have threads with nothing to do
  end = start + (u64_t)params->per_thread;
  if(end > params->count)
    end = params->count;
  for(int i = 0;i < 16 * job->n_tail_chunks;i++)
    tail[i] = job->tail[i];
  write_nonce(job,crc_table,tail,params->first + start);
  for(u64_t k = start;k < end;k++)
  {
    for(int i = 0;i < 5;i++)
      hash[i] = job->midstate[i];
    for(int c = 0;c < job->n_tail_chunks;c++)
      sha1_update_metal(&tail[16 * c],hash);
    if((hash[4] & mask) == 0u)
    {
      u32_t idx = atomic_fetch_add_explicit(n_hits,1u,memory_order_relaxed);
      if(idx < METAL_MAX_HITS)
        hits[idx] = params->first + k;
    }
    next_nonce(job,crc_table,tail);
  }
}
