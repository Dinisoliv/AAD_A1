//
// AAD_A1 --- Group 2: MPI search program (recommended): several processes (ranks), on one or more machines, each one
//            running any engine of aad_engines.h, share one search
//
// build:  make sha1_mpi      (mpicc; not part of make all, so machines without MPI still build everything else)
// test:   make mpi_test      (3 ranks, every engine, every example file; see MPG)
// usage:  mpirun -np P [--bind-to none] ./sha1_mpi [-e ENGINE | -E LIST] [-z BITS] [-s START] [-S SLOT_BITS] [-o OUT] FILE
//         mpirun -np P [--bind-to none] ./sha1_mpi -B SECONDS [-r REPEATS] [-c CSV] [-m LABEL] [-e ENGINE | -E LIST] FILE
//         mpirun -np P ./sha1_mpi -T [-e ENGINE | -E LIST] FILE
//           -e ENGINE     engine of every rank (default: scalar)
//           -E LIST       one engine per rank (MPI): rank r runs item r of the comma-separated LIST, the last item
//                         for the ranks after it, e.g. -E cuda,omp: rank 0 cuda, ranks 1.. omp; -E overrides -e
//           -S SLOT_BITS  slot size = 2^SLOT_BITS counters (default 30, see MPB)
//           the other options as in sha1_search; only rank 0's -z, -s, -S, -o, -B, -r, -c, -m and FILE are used
//         --bind-to none: by default Open MPI pins each rank to ONE core, which cripples a multi-core engine (omp_*)
//         inside a rank; a rank whose engine is multi-core but has only one core warns about it (MPH)
//
// MPA: rank 0 loads FILE with the usual front-ends and broadcasts the search job (MPI_Bcast of the struct: the same
//      bytes on every 64-bit little-endian machine, x86 and ARM), plus its settings; only rank 0 reads or writes files
// MPB: the counters are cut into slots of 2^SLOT_BITS counters; rank r owns slots r, r+P, r+2P, ... (interleaved), so
//      no counter is searched twice and nobody waits for anybody (a fast rank simply gets further); inside a slot a
//      rank calls its engine in its own batch size (CUDA ~2^30, scalar 2^20), so the SLOT, not the batch, decides
//      who owns which counters (ranks with different engines would otherwise overlap)
// MPC: a rank that finds a hit sends it to rank 0 (tag HIT; a small message: MPI_Send returns at once, it is
//      buffered); rank 0 checks HIT messages between its own engine batches (MPI_Iprobe never waits)
// MPD: rank 0 checks every hit with a full SHA1 of the modified file (not trusting any engine), saves the first good
//      one and sends STOP to every rank; every rank checks for STOP between engine batches (MPI_Iprobe), so it stops
//      within one batch; a bad hit is reported and ignored
// MPE: at the end every rank sends its numbers to rank 0 (MPI_Gather): attempts, search time, hits sent; rank 0 then
//      receives the HIT messages still on their way (MPI wants every message received before MPI_Finalize)
// MPF: benchmark mode (-B): every run, all ranks search for SECONDS (hits counted, no stop); attempts/min per rank and
//      in total, median of the runs; the total is the SUM of the ranks' own attempts/min: each rank stops at its first
//      engine call that ends after SECONDS, so a rank with long calls (omp ~1 s) runs a bit longer, and dividing all
//      attempts by that longest time would wrongly lower the total (measured: GPU + CPU below the GPU alone); CSV in the format of sha1_search -B:
//      one line per rank (its engine) and a total line (engine "mpi"), with the energy of MPK
// MPK: energy on any number of machines: on each machine ONE rank (the lowest rank on that host) reads that machine's
//      CPU (RAPL) and GPU (NVML) energy before and after each run (after a barrier, so every rank of the machine has
//      finished); rank 0 adds the machines; if any machine cannot read a counter, that total is NA (never a sum that
//      silently misses a machine)
// MPG: test mode (-T): all ranks search the SAME fixed range at 16 bits (small slots, a count that is not a multiple
//      of the slot, so the split is uneven; engine calls of 5000 + 1000 x rank counters, so each slot takes several
//      calls, as in a real search where a slot is much bigger than a batch, and each rank its own size); -E LIST:
//      every rank tests its own engine in the same run (a mixed test); rank 0 gathers every hit (MPI_Gatherv) and compares the set with the
//      scalar engine on the same range, and checks each hit with a full SHA1; without -e: every engine, in turn
// MPH: the single-core warning: a multi-core engine (omp*) in a rank that may run on one core only (Linux)
// MPJ: STOP is only seen between engine calls, and a full batch can take ~1 s (omp: 2^28 counters); in search mode each
//      rank sizes its calls to ~CALL_SECONDS of work from its own measured speed (never more than its engine's batch,
//      so a GPU keeps its big batch), so every rank stops within ~0.25 s of a hit; the summary reports the time TO
//      the hit (rank 0's clock) and the sum of the ranks' rates (as in MPF)
// MPI: -E LIST gives each rank its own engine (e.g. GPU + CPU in one search); MPI's own way, the colon syntax
//      (mpirun -np 1 ./sha1_mpi -e cuda F : -np 1 ./sha1_mpi -e omp F), crashes the mpirun of Ubuntu's Open MPI
//      5.0.10 / PRRTE 3.0.13 (a segfault even with a hello-world program), so the choice is made inside the
//      program: one command, and it works with any MPI implementation
//

#ifdef __linux__
# define _GNU_SOURCE // sched_getaffinity(), CPU_COUNT()
# include <sched.h>
#endif
#include <mpi.h>
#include <math.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "aad_data_types.h"
#include "aad_sha1_cpu.h"
#include "aad_search.h"
#include "aad_file_core.h"
#include "aad_formats.h"
#include "aad_engines.h"
#include "aad_bench.h"

#define TAG_HIT          1
#define TAG_STOP         2
#define DEFAULT_SLOT_BITS 30
#define TEST_SLOT_BITS   16
#define TEST_FIRST       777ull
#define TEST_COUNT       ((1ull << 21) + 12345ull) // not a multiple of the test slot: the last slot is partial
#define TEST_MAX_HITS    1024
#define TEST_CHUNK       5000ull // engine calls of at most 5000 + 1000 x rank counters: several per slot, the last
                                 // one partial, and a different size on each rank (like ranks with different engines)
#define NAME_SIZE        256
#define CALL_SECONDS     0.25         // MPJ: target time of one engine call in search mode
#define FIRST_CALL       (1ull << 24) // MPJ: the first call, before the speed of the rank is known

// rank 0's settings, broadcast to every rank (MPA)
typedef struct
{
  u64_t first;
  int slot_bits;
  int zero_bits;
  double bench_seconds;
  int repeats;
  int test;
  int ok;        // 0: rank 0 could not prepare the job, every rank exits
}
settings_t;

static int rank,n_ranks;

static void usage(const char *program)
{
  if(rank == 0)
    fprintf(stderr,"usage: mpirun -np P %s [-e ENGINE | -E LIST] [-z BITS] [-s START] [-S SLOT_BITS] [-o OUT] FILE\n"
                   "       mpirun -np P %s -B SECONDS [-r REPEATS] [-c CSV] [-m LABEL] [-e ENGINE | -E LIST] FILE\n"
                   "       mpirun -np P %s -T [-e ENGINE | -E LIST] FILE\n"
                   "       (-E cuda,omp: rank 0 runs cuda, the other ranks omp)\n",program,program,program);
  MPI_Finalize();
  exit(1);
}

// "dir/name.ext" -> "dir/name_final.ext" (same as sha1_search)
static void default_output_name(const char *in,char *out,size_t size)
{
  const char *dot = strrchr(in,'.');
  const char *slash = strrchr(in,'/');
  if(dot == NULL || (slash != NULL && dot < slash))
    snprintf(out,size,"%s_final",in);
  else
    snprintf(out,size,"%.*s_final%s",(int)(dot - in),in,dot);
}

// MPH
static void warn_if_single_core(const engine_info_t *e)
{
#ifdef __linux__
  cpu_set_t set;
  if(strncmp(e->name,"omp",3) == 0 && sched_getaffinity(0,sizeof(set),&set) == 0 && CPU_COUNT(&set) == 1)
    fprintf(stderr,"rank %d: engine %s uses many cores, but this rank may run on ONE core only; "
                   "start mpirun with --bind-to none\n",rank,e->name);
#else
  (void)e;
#endif
}

// "host: CPU model (N cores) + GPU", per rank
static void rank_machine(char *name,size_t size)
{
  char host[64] = "?",machine[NAME_SIZE];
  gethostname(host,sizeof(host));
  host[sizeof(host) - 1] = '\0';
  machine_name(machine,sizeof(machine));
  snprintf(name,size,"%s: %s",host,machine);
}

// MPD: full SHA1 check of a hit; on a good one the modified file is in g (a copy of the loaded file)
static int check_hit(const search_job_t *job,const file_buf_t *f,u64_t counter,file_buf_t *g,char hex[41])
{
  u32_t hash[5];
  memcpy(g->data,f->data,(size_t)f->size);
  g->size = f->size;
  apply_counter(job,counter,g);
  sha1_buffer(g->data,g->size,hash);
  sha1_to_hex(hash,hex);
  return (hash[4] & hit_mask(job->zero_bits)) == 0u;
}


//
// MPB: next_chunk() --- the ONLY place that decides which counters this rank searches next (search, benchmark and
//      test mode all use it, so the test checks the same splitting the search uses)
//
//   this rank's slots are r, r+P, r+2P, ...; *slot and *pos (counters already done in it) say where it is; returns the
//   first counter of the next engine call and its size *n (at most `batch`, never past the end of the slot
//   or past `end`); *n = 0 when this rank has nothing left before `end`
//

static u64_t next_chunk(u64_t batch,u64_t first,int slot_bits,u64_t end,u64_t *slot,u64_t *pos,u64_t *n)
{
  const u64_t size = 1ull << slot_bits;
  u64_t c = first + *slot * size + *pos;

  *n = 0;
  if(c >= end)
    return c;
  *n = size - *pos;
  if(*n > batch)
    *n = batch;
  if(*n > end - c)
    *n = end - c;
  *pos += *n;
  if(*pos == size)
  { // this slot is done: the next one of this rank
    *pos = 0;
    *slot += (u64_t)n_ranks;
  }
  return c;
}


//
// search mode (MPB..MPE)
//

static int search(const engine_info_t *e,const search_job_t *job,const settings_t *s,const file_buf_t *f,const char *out_name)
{
  u64_t my_slot = (u64_t)rank,pos = 0,attempts = 0,hits[16],found_counter = 0;
  u64_t cap = (e->batch < FIRST_CALL) ? e->batch : FIRST_CALL; // MPJ
  double hit_seconds = 0.0;
  int sent = 0,received = 0,found = 0,stop = 0,flag,status = 0;
  file_buf_t g = { NULL,0 };
  char hex[41] = "";
  MPI_Status st;

  if(rank == 0)
  {
    g.data = (u08_t *)malloc((size_t)f->size + FILE_EXTRA_BYTES);
    printf("%d ranks, slots of 2^%d counters; rank 0 engine %s, %d zero bits, start %llu\n",n_ranks,s->slot_bits,e->name,
           job->zero_bits,(unsigned long long)s->first);
    fflush(stdout);
  }
  MPI_Barrier(MPI_COMM_WORLD);
  double t0 = MPI_Wtime();
  while(!stop)
  {
    {
      u64_t n,c = next_chunk(cap,s->first,s->slot_bits,~(u64_t)0,&my_slot,&pos,&n);
      if(n == 0)
      {
        if(rank == 0)
          fprintf(stderr,"the counter wrapped around without a hit\n");
        MPI_Abort(MPI_COMM_WORLD,1);
      }
      double tc = MPI_Wtime();
      int h = e->fn(job,c,n,hits,16);
      tc = MPI_Wtime() - tc;
      attempts += n;
      if(tc > 0.0)
      { // MPJ: the next call takes ~CALL_SECONDS at this rank's speed (at least 2^16, at most the engine's batch)
        double want = (double)n / tc * CALL_SECONDS;
        cap = (want >= (double)e->batch) ? e->batch : (want < 65536.0) ? 65536u : (u64_t)want;
      }
      if(h > 0)
      { // MPC: hits are in increasing order, the first one is enough
        if(rank == 0)
        {
          if(!found && check_hit(job,f,hits[0],&g,hex))
          {
            found = 1;
            found_counter = hits[0];
          }
          else if(!found)
            fprintf(stderr,"BUG: rank 0 engine %s reported counter %llu, but the file's SHA1 is %s\n",e->name,
                    (unsigned long long)hits[0],hex);
        }
        else
        {
          MPI_Send(&hits[0],1,MPI_UINT64_T,0,TAG_HIT,MPI_COMM_WORLD);
          sent++;
        }
      }
      if(rank == 0)
      { // MPC: hits of the other ranks
        for(MPI_Iprobe(MPI_ANY_SOURCE,TAG_HIT,MPI_COMM_WORLD,&flag,&st);flag;
            MPI_Iprobe(MPI_ANY_SOURCE,TAG_HIT,MPI_COMM_WORLD,&flag,&st))
        {
          u64_t counter;
          MPI_Recv(&counter,1,MPI_UINT64_T,st.MPI_SOURCE,TAG_HIT,MPI_COMM_WORLD,MPI_STATUS_IGNORE);
          received++;
          if(found)
            continue;
          if(check_hit(job,f,counter,&g,hex))
          {
            found = 1;
            found_counter = counter;
          }
          else
            fprintf(stderr,"BUG: rank %d reported counter %llu, but the file's SHA1 is %s\n",st.MPI_SOURCE,
                    (unsigned long long)counter,hex);
        }
        if(found)
        { // MPD: STOP to everybody (a small message: MPI_Send returns at once)
          char one = 1;
          hit_seconds = MPI_Wtime() - t0;
          for(int r = 1;r < n_ranks;r++)
            MPI_Send(&one,1,MPI_CHAR,r,TAG_STOP,MPI_COMM_WORLD);
          stop = 1;
        }
      }
      else
      { // MPD
        MPI_Iprobe(0,TAG_STOP,MPI_COMM_WORLD,&flag,MPI_STATUS_IGNORE);
        if(flag)
        {
          char one;
          MPI_Recv(&one,1,MPI_CHAR,0,TAG_STOP,MPI_COMM_WORLD,MPI_STATUS_IGNORE);
          stop = 1;
        }
      }
    }
  }
  double seconds = MPI_Wtime() - t0;

  // MPE: the numbers of every rank
  double mine[3] = { (double)attempts,seconds,(double)sent },*all = NULL;
  char machine[NAME_SIZE],*machines = NULL,engine[64],*rank_engines = NULL;
  rank_machine(machine,sizeof(machine));
  snprintf(engine,sizeof(engine),"%s",e->name);
  if(rank == 0)
  {
    all = (double *)malloc(3u * (size_t)n_ranks * sizeof(double));
    machines = (char *)malloc((size_t)n_ranks * NAME_SIZE);
    rank_engines = (char *)malloc((size_t)n_ranks * 64u);
  }
  MPI_Gather(mine,3,MPI_DOUBLE,all,3,MPI_DOUBLE,0,MPI_COMM_WORLD);
  MPI_Gather(machine,NAME_SIZE,MPI_CHAR,machines,NAME_SIZE,MPI_CHAR,0,MPI_COMM_WORLD);
  MPI_Gather(engine,64,MPI_CHAR,rank_engines,64,MPI_CHAR,0,MPI_COMM_WORLD);
  if(rank == 0)
  {
    // MPE: receive the HIT messages that are still on their way (found after STOP was sent): every rank said how many
    //      it sent, so rank 0 waits (MPI_Recv) for exactly the ones it has not received yet; they all arrive
    int expected = 0;
    for(int r = 1;r < n_ranks;r++)
      expected += (int)all[3 * r + 2];
    for(;received < expected;received++)
    {
      u64_t counter;
      MPI_Recv(&counter,1,MPI_UINT64_T,MPI_ANY_SOURCE,TAG_HIT,MPI_COMM_WORLD,MPI_STATUS_IGNORE);
    }
    double total = 0.0,longest = 0.0,rate = 0.0;
    for(int r = 0;r < n_ranks;r++)
    {
      printf("  rank %d (%s, %s): %.4g attempts in %.1f s, %.4g attempts/min\n",r,&machines[r * NAME_SIZE],&rank_engines[r * 64],
             all[3 * r],all[3 * r + 1],60.0 * all[3 * r] / all[3 * r + 1]);
      total += all[3 * r];
      rate += 60.0 * all[3 * r] / all[3 * r + 1];
      if(all[3 * r + 1] > longest)
        longest = all[3 * r + 1];
    }
    printf("  total (mpi, %d ranks): %.4g attempts, %.4g attempts/min (sum of the ranks); last rank stopped after %.1f s\n",
           n_ranks,total,rate,longest);
    if(found)
    {
      if(save_file(out_name,&g) != 0)
        status = 1;
      printf("hit: counter %llu after %.1f s (checked with a full SHA1)\n%s  %s\n",(unsigned long long)found_counter,hit_seconds,
             hex,out_name);
    }
    free(all);
    free(machines);
    free(rank_engines);
    free(g.data);
  }
  return status;
}


//
// benchmark mode (MPF)
//

// one run: my slots, engine batches, until `seconds` have passed; *slot is where the next run continues
static u64_t bench_slots(const engine_info_t *e,const search_job_t *job,const settings_t *s,double seconds,u64_t *slot,
                         u64_t *pos,double *elapsed,int *n_hits)
{
  u64_t attempts = 0,hits[16],n;
  double t0 = MPI_Wtime(),t;

  *n_hits = 0;
  do
  {
    u64_t c = next_chunk(e->batch,s->first,s->slot_bits,~(u64_t)0,slot,pos,&n);
    *n_hits += e->fn(job,c,n,hits,16);
    attempts += n;
    t = MPI_Wtime() - t0;
  }
  while(t < seconds);
  *elapsed = t;
  return attempts;
}

// MPK: 1 if no lower rank runs on the same host as rank r (hosts: every rank's host name, 64 bytes each)
static int first_on_host(const char *hosts,int r)
{
  for(int q = 0;q < r;q++)
    if(strcmp(&hosts[q * 64],&hosts[r * 64]) == 0)
      return 0;
  return 1;
}

static int benchmark(const engine_info_t *e,const search_job_t *job,const settings_t *s,const char *file_name,
                     const char *label,const char *csv_name)
{
  u64_t slot = (u64_t)rank,pos = 0;
  double elapsed,rank_per_min[BENCH_MAX_REPEATS],total_per_min[BENCH_MAX_REPEATS],per_joule[BENCH_MAX_REPEATS];
  double gpu_per_joule[BENCH_MAX_REPEATS];
  char machine[NAME_SIZE],*machines = NULL,engine[64],*rank_engines = NULL,date[32],host[64] = "?",*hosts = NULL;
  int n_hits,repeats = (s->repeats < 1) ? 1 : (s->repeats > BENCH_MAX_REPEATS) ? BENCH_MAX_REPEATS : s->repeats;
  int n_machines = 0,reader = 1,status = 0;
  double *all = NULL;
  FILE *fp = NULL;
  time_t now = time(NULL);

  if(label == NULL)
    label = "";
  rank_machine(machine,sizeof(machine));
  gethostname(host,sizeof(host));
  host[sizeof(host) - 1] = '\0';
  snprintf(engine,sizeof(engine),"%s",e->name);
  if(rank == 0)
  {
    all = (double *)malloc(5u * (size_t)n_ranks * sizeof(double));
    machines = (char *)malloc((size_t)n_ranks * NAME_SIZE);
    rank_engines = (char *)malloc((size_t)n_ranks * 64u);
  }
  hosts = (char *)malloc((size_t)n_ranks * 64u); // every rank needs every host name (MPK)
  MPI_Gather(machine,NAME_SIZE,MPI_CHAR,machines,NAME_SIZE,MPI_CHAR,0,MPI_COMM_WORLD);
  MPI_Gather(engine,64,MPI_CHAR,rank_engines,64,MPI_CHAR,0,MPI_COMM_WORLD);
  MPI_Allgather(host,64,MPI_CHAR,hosts,64,MPI_CHAR,MPI_COMM_WORLD);
  for(int r = 0;r < n_ranks;r++)
    if(first_on_host(hosts,r))
    { // MPK: rank r reads the energy of its machine
      n_machines++;
      if(r == rank)
        reader = 1;
    }
    else if(r == rank)
      reader = 0;
  if(rank == 0)
  {
    strftime(date,sizeof(date),"%Y-%m-%d %H:%M",localtime(&now));
    printf("benchmark: %d ranks on %d machine%s, %s (%d tail chunk%s), %d x %.0f s after %.0f s warm-up\n",n_ranks,
           n_machines,(n_machines == 1) ? "" : "s (energy: the sum of the machines)",file_name,job->n_tail_chunks,
           (job->n_tail_chunks == 1) ? "" : "s",repeats,s->bench_seconds,BENCH_WARMUP_SECONDS);
    fflush(stdout);
    if(csv_name != NULL)
    {
      csv_upgrade_header(csv_name);
      if((fp = fopen(csv_name,"a")) == NULL)
      {
        fprintf(stderr,"cannot write \"%s\" (does its folder exist?)\n",csv_name);
        status = -1;
      }
      else if(ftell(fp) == 0)
        fprintf(fp,"%s\n",BENCH_CSV_HEADER);
    }
  }
  MPI_Barrier(MPI_COMM_WORLD);
  (void)bench_slots(e,job,s,BENCH_WARMUP_SECONDS,&slot,&pos,&elapsed,&n_hits); // warm-up, not counted
  for(int run = 0;run < repeats;run++)
  {
    rapl_t r0,r1;
    gpu_energy_t g0,g1;
    memset(&r0,0,sizeof(r0));
    memset(&g0,0,sizeof(g0)); // (read only by the energy reader of each machine, MPK)
    MPI_Barrier(MPI_COMM_WORLD); // every rank starts the run together
    if(reader)
    {
      rapl_read(&r0);
      gpu_energy_read(&g0);
    }
    u64_t attempts = bench_slots(e,job,s,s->bench_seconds,&slot,&pos,&elapsed,&n_hits);
    MPI_Barrier(MPI_COMM_WORLD); // MPK: every rank of every machine has finished the run
    double cpu_j = NAN,gpu_j = NAN;
    if(reader)
    {
      gpu_energy_read(&g1);
      rapl_read(&r1);
      cpu_j = rapl_joules(&r0,&r1);
      gpu_j = gpu_joules(&g0,&g1);
    }
    double mine[5] = { (double)attempts,elapsed,(double)n_hits,cpu_j,gpu_j };
    MPI_Gather(mine,5,MPI_DOUBLE,all,5,MPI_DOUBLE,0,MPI_COMM_WORLD);
    if(rank != 0)
      continue;
    double total = 0.0,longest = 0.0,hits = 0.0,rate = 0.0,joules = 0.0,gjoules = 0.0;
    for(int r = 0;r < n_ranks;r++)
    {
      total += all[5 * r];
      hits += all[5 * r + 2];
      rate += 60.0 * all[5 * r] / all[5 * r + 1]; // MPF: the sum of the ranks' own rates (see below)
      if(all[5 * r + 1] > longest)
        longest = all[5 * r + 1];
    }
    for(int r = 0;r < n_ranks;r++)
      if(first_on_host(hosts,r))
      { // MPK: one reading per machine; NAN (a machine without that counter) makes the sum NAN
        joules += all[5 * r + 3];
        gjoules += all[5 * r + 4];
      }
    rank_per_min[run] = 60.0 * all[0] / all[1];
    total_per_min[run] = rate;
    per_joule[run] = (isnan(joules) || joules <= 0.0) ? NAN : total / joules;
    gpu_per_joule[run] = (isnan(gjoules) || gjoules <= 0.0) ? NAN : total / gjoules;
    printf("  run %d: total %.4g attempts/min",run + 1,total_per_min[run]);
    for(int r = 0;r < n_ranks;r++)
      printf("%s rank %d %.4g",(r == 0) ? " (" : ",",r,60.0 * all[5 * r] / all[5 * r + 1]);
    printf(")");
    if(!isnan(per_joule[run]))
      printf(", CPU %.1f W, %.4g attempts/J",joules / longest,per_joule[run]);
    if(!isnan(gpu_per_joule[run]))
      printf(", GPU %.1f W, %.4g attempts/J",gjoules / longest,gpu_per_joule[run]);
    printf("\n");
    fflush(stdout);
    if(fp != NULL)
    { // one line per rank (its engine, no energy: shared by all ranks) and one total line (engine "mpi")
      for(int r = 0;r < n_ranks;r++)
        fprintf(fp,"%s,%s-rank%d,\"%s\",%s,%s,%d,%d,%.3f,%.0f,%.0f,%.0f,NA,NA,NA,NA,NA\n",date,label,r,&machines[r * NAME_SIZE],
                &rank_engines[r * 64],file_name,job->n_tail_chunks,job->zero_bits,all[5 * r + 1],all[5 * r],
                60.0 * all[5 * r] / all[5 * r + 1],all[5 * r + 2]);
      fprintf(fp,"%s,%s,\"%d ranks on %d machine%s (rank 0: %s)\",mpi,%s,%d,%d,%.3f,%.0f,%.0f,%.0f,",date,label,n_ranks,
              n_machines,(n_machines == 1) ? "" : "s",hosts,file_name,job->n_tail_chunks,job->zero_bits,longest,total,
              total_per_min[run],hits);
      if(isnan(per_joule[run]))
        fprintf(fp,"NA,NA,");
      else
        fprintf(fp,"%.3f,%.0f,",joules,per_joule[run]);
      if(isnan(gpu_per_joule[run]))
        fprintf(fp,"NA,NA,");
      else
        fprintf(fp,"%.3f,%.0f,",gjoules,gpu_per_joule[run]);
      if(isnan(per_joule[run]) || isnan(gpu_per_joule[run]))
        fprintf(fp,"NA\n");
      else
        fprintf(fp,"%.0f\n",total / (joules + gjoules));
    }
  }
  if(rank == 0)
  {
    double m = median(total_per_min,repeats),mj = median(per_joule,repeats),gj = median(gpu_per_joule,repeats);
    printf("ranks:          ");
    for(int r = 0;r < n_ranks;r++)
      printf("%s%d = %s, %s",(r == 0) ? "" : "; ",r,&rank_engines[r * 64],&machines[r * NAME_SIZE]);
    printf("\nattempts/min:   %.4g in total (median of %d); rank 0 alone %.4g\n",m,repeats,median(rank_per_min,repeats));
    printf("expected time:  %.1f s per hit with %d zero bits\n",ldexp(1.0,job->zero_bits) / (m / 60.0),job->zero_bits);
    if(!isnan(mj))
      printf("energy:         %.4g attempts/J (whole CPU package)\n",mj);
    if(!isnan(gj))
      printf("GPU energy:     %.4g attempts/J (whole GPU board, NVML)\n",gj);
    if(fp != NULL)
      fclose(fp);
    free(all);
    free(machines);
    free(rank_engines);
  }
  free(hosts);
  return status;
}


//
// test mode (MPG): every rank searches its slots of one fixed range; rank 0 compares the union with scalar
//

static int compare_u64(const void *a,const void *b)
{
  u64_t x = *(const u64_t *)a,y = *(const u64_t *)b;
  return (x > y) - (x < y);
}

static int test_engine(const engine_info_t *e,const char *what,const search_job_t *job,const file_buf_t *f,const char *file_name)
{
  static u64_t mine[TEST_MAX_HITS],all[TEST_MAX_HITS],ref[TEST_MAX_HITS];
  u64_t slot = (u64_t)rank,pos = 0,n;
  int n_mine = 0,counts[1024],offsets[1024],n_all = 0,ok = 1;

  for(;;)
  {
    u64_t cap = TEST_CHUNK + 1000u * (u64_t)rank;
    u64_t h[TEST_MAX_HITS],c = next_chunk((e->batch < cap) ? e->batch : cap,TEST_FIRST,TEST_SLOT_BITS,TEST_FIRST + TEST_COUNT,&slot,&pos,&n);
    if(n == 0)
      break;
    int k = e->fn(job,c,n,h,TEST_MAX_HITS);
    for(int i = 0;i < k && n_mine < TEST_MAX_HITS;i++)
      mine[n_mine++] = h[i];
  }
  MPI_Gather(&n_mine,1,MPI_INT,counts,1,MPI_INT,0,MPI_COMM_WORLD);
  if(rank == 0)
    for(int r = 0;r < n_ranks;r++)
    {
      offsets[r] = n_all;
      n_all += counts[r];
    }
  MPI_Gatherv(mine,n_mine,MPI_UINT64_T,all,counts,offsets,MPI_UINT64_T,0,MPI_COMM_WORLD);
  if(rank != 0)
    return 1;
  int n_ref = search_scalar(job,TEST_FIRST,TEST_COUNT,ref,TEST_MAX_HITS);
  qsort(all,(size_t)n_all,sizeof(u64_t),compare_u64);
  ok = (n_ref > 0 && n_all == n_ref && memcmp(all,ref,(size_t)n_ref * sizeof(u64_t)) == 0);
  if(ok)
  { // every hit, checked with a full SHA1 of the modified file
    file_buf_t g = { (u08_t *)malloc((size_t)f->size + FILE_EXTRA_BYTES),f->size };
    char hex[41];
    for(int i = 0;i < n_all && ok;i++)
      ok = check_hit(job,f,all[i],&g,hex);
    free(g.data);
  }
  printf("  [%s] %s on %s, %d ranks: %d hits = scalar's %d on %llu counters from %llu (slots of 2^%d, calls of <= %llu + 1000 x rank), each checked with a full SHA1\n",
         ok ? " ok " : "FAIL",what,file_name,n_ranks,n_all,n_ref,(unsigned long long)TEST_COUNT,
         (unsigned long long)TEST_FIRST,TEST_SLOT_BITS,(unsigned long long)TEST_CHUNK);
  fflush(stdout);
  return ok;
}


// MPI: item min(rank, number of items - 1) of the comma-separated list, copied into name
static void rank_engine_name(const char *list,char *name,size_t size)
{
  int item = 0;
  const char *p = list,*comma;

  while(item < rank && (comma = strchr(p,',')) != NULL)
  {
    p = comma + 1;
    item++;
  }
  comma = strchr(p,',');
  snprintf(name,size,"%.*s",(comma != NULL) ? (int)(comma - p) : (int)strlen(p),p);
}

int main(int argc,char **argv)
{
  const char *engine_name = NULL,*engine_list = NULL,*out_name = NULL,*csv_name = NULL,*label = NULL;
  char out_buffer[1024],list_item[64];
  settings_t s = { 0,DEFAULT_SLOT_BITS,32,0.0,1,0,0 };
  file_buf_t f = { NULL,0 };
  static search_job_t job;
  int opt,status = 0;

  MPI_Init(&argc,&argv);
  MPI_Comm_rank(MPI_COMM_WORLD,&rank);
  MPI_Comm_size(MPI_COMM_WORLD,&n_ranks);

  // 1. options (every rank reads its own: the engine may differ per rank)
  while((opt = getopt(argc,argv,"e:E:z:s:S:o:B:r:c:m:T")) != -1)
    switch(opt)
    {
      case 'e': engine_name = optarg; break;
      case 'E': engine_list = optarg; break;
      case 'z': s.zero_bits = atoi(optarg); break;
      case 's': s.first = strtoull(optarg,NULL,0); break;
      case 'S': s.slot_bits = atoi(optarg); break;
      case 'o': out_name = optarg; break;
      case 'B': s.bench_seconds = atof(optarg); break;
      case 'r': s.repeats = atoi(optarg); break;
      case 'c': csv_name = optarg; break;
      case 'm': label = optarg; break;
      case 'T': s.test = 1; break;
      default:  usage(argv[0]);
    }
  if(optind != argc - 1 || s.slot_bits < 10 || s.slot_bits > 40 || n_ranks > 1024)
    usage(argv[0]);
  const char *in_name = argv[optind];
  if(engine_list != NULL)
  { // MPI: this rank's item of the list
    rank_engine_name(engine_list,list_item,sizeof(list_item));
    engine_name = list_item;
  }
  if(out_name == NULL)
  {
    default_output_name(in_name,out_buffer,sizeof(out_buffer));
    out_name = out_buffer;
  }

  // 2. MPA: rank 0 prepares the job and broadcasts it with its settings
  if(rank == 0)
    s.ok = (prepare_file(in_name,s.test ? 16 : s.zero_bits,&f,&job) == 0);
  MPI_Bcast(&s,(int)sizeof(s),MPI_BYTE,0,MPI_COMM_WORLD);
  if(!s.ok)
  {
    MPI_Finalize();
    return 1;
  }
  MPI_Bcast(&job,(int)sizeof(job),MPI_BYTE,0,MPI_COMM_WORLD);

  // 3. the mode
  if(s.test)
  { // MPG: with -E every rank tests ITS engine together (a mixed test); otherwise one engine (-e) or every engine of
    //      the list, in the same order on every rank
    int all_ok = 1;
    if(engine_list != NULL)
    {
      const engine_info_t *e = find_engine(engine_name);
      if(e == NULL)
        MPI_Abort(MPI_COMM_WORLD,1);
      all_ok = test_engine(e,engine_list,&job,&f,in_name);
    }
    else
      for(int i = 0;i < N_ENGINES;i++)
        if(engine_name == NULL || strcmp(engines[i].name,engine_name) == 0)
          all_ok &= test_engine(&engines[i],engines[i].name,&job,&f,in_name);
    status = (rank == 0 && !all_ok) ? 1 : 0;
  }
  else
  {
    const engine_info_t *e = find_engine((engine_name != NULL) ? engine_name : "scalar");
    if(e == NULL)
      MPI_Abort(MPI_COMM_WORLD,1); // a typo in one rank's engine: stop every rank
    warn_if_single_core(e);
    if(s.bench_seconds > 0.0)
      status = (benchmark(e,&job,&s,in_name,label,csv_name) == 0) ? 0 : 1;
    else
      status = search(e,&job,&s,&f,out_name);
  }
  free(f.data);
  MPI_Finalize();
  return status;
}
