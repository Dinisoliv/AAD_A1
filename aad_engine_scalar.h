//
// AAD_A1 --- scalar engine (mandatory): one CPU core, no SIMD instructions
//
// the baseline: every other engine is compared with it (speedup = engine attempts/min / scalar attempts/min)
//
// follows the engine interface of aad_search.h (search_engine_t):
//   searches the counters first .. first+count-1, stores up to max_hits winning counters, returns the number of hits
//
// requires: aad_sha1_cpu.h, aad_search.h
//

#ifndef AAD_ENGINE_SCALAR
#define AAD_ENGINE_SCALAR

__attribute__((unused))
static int search_scalar(const search_job_t *job,u64_t first,u64_t count,u64_t *hits,int max_hits)
{
  u32_t tail[MAX_TAIL_CHUNKS * 16]; // our own copy: job->tail is never modified (several engines/threads may share the job)
  u32_t hash[5];
  u32_t mask = hit_mask(job->zero_bits);
  int n_hits = 0;

  for(int i = 0;i < 16 * job->n_tail_chunks;i++)
    tail[i] = job->tail[i];
  write_nonce(job,tail,first);       // the digits of the first counter (divisions, only once)
  for(u64_t k = 0;k < count;k++)
  {
    // one attempt: start from the midstate, hash the tail chunks (same as job_hash(), written out for speed)
    hash[0] = job->midstate[0];
    hash[1] = job->midstate[1];
    hash[2] = job->midstate[2];
    hash[3] = job->midstate[3];
    hash[4] = job->midstate[4];
    for(int c = 0;c < job->n_tail_chunks;c++)
      sha1_update(&tail[16 * c],hash);
    // hit?
    if((hash[4] & mask) == 0u)
    {
      if(n_hits < max_hits)
        hits[n_hits] = first + k;
      n_hits++;
    }
    // next counter (odometer, no divisions)
    next_nonce(job,tail);
  }
  return n_hits;
}

#endif
