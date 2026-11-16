//
// AAD_A1 --- common part: benchmark harness (step 7)
//
// the SAME protocol for every engine (V1):
//   1. warm-up: 1 s of searching that is not counted (the CPU raises its clock, caches fill)
//   2. `repeats` runs: call the engine on batches until `seconds` of wall time have passed, count the attempts
//   3. report the MEDIAN attempts/min of the runs (one unlucky run, e.g. a background program, does not count)
//
// results (X1): printed on the screen and, optionally, one CSV line per run appended to a file
// energy  (Y1): CPU RAPL counters /sys/class/powercap/intel-rapl:N/energy_uj (Intel, and recent AMD on Linux),
//               read before and after each run -> joules and attempts per joule; "NA" if they cannot be read
//               (recent Linux needs: sudo chmod a+r /sys/class/powercap/intel-rapl:*/energy_uj)
//               GPU engines need another source (nvidia-smi / NVML)
// machine (Z1): the CPU model from /proc/cpuinfo + the number of cores, plus a label chosen by the user (-m)
//
// requires: aad_search.h, aad_engines.h, <time.h>, <stdio.h>, <stdlib.h>, <string.h>, <unistd.h>
//

#ifndef AAD_BENCH
#define AAD_BENCH

#include <math.h>

#define BENCH_WARMUP_SECONDS 1.0
#define BENCH_MAX_REPEATS   32
#define RAPL_MAX_PACKAGES    8


//
// wall-clock time in seconds (CLOCK_MONOTONIC never jumps, unlike the time of day)
//

static double now_seconds(void)
{
  struct timespec t;
  (void)clock_gettime(CLOCK_MONOTONIC,&t);
  return (double)t.tv_sec + 1.0e-9 * (double)t.tv_nsec;
}


//
// energy (Y1)
//

typedef struct
{
  int n;                                  // number of CPU packages (sockets) found; 0 = energy not available
  double joules[RAPL_MAX_PACKAGES];       // counter value of each package
  double range[RAPL_MAX_PACKAGES];        // the counter wraps around to 0 after this value
}
rapl_t;

static int read_number(const char *path,double *value)
{
  unsigned long long v;
  FILE *fp = fopen(path,"r");
  if(fp == NULL)
    return -1;
  int ok = (fscanf(fp,"%llu",&v) == 1);
  fclose(fp);
  if(!ok)
    return -1;
  *value = 1.0e-6 * (double)v; // micro-joules -> joules
  return 0;
}

static void rapl_read(rapl_t *r)
{
  char path[96];
  r->n = 0;
  for(int p = 0;p < RAPL_MAX_PACKAGES;p++)
  {
    snprintf(path,sizeof(path),"/sys/class/powercap/intel-rapl:%d/energy_uj",p);
    if(read_number(path,&r->joules[r->n]) != 0)
      continue;
    snprintf(path,sizeof(path),"/sys/class/powercap/intel-rapl:%d/max_energy_range_uj",p);
    if(read_number(path,&r->range[r->n]) != 0)
      r->range[r->n] = 0.0;
    r->n++;
  }
}

// joules used between two readings, NAN if not available
static double rapl_joules(const rapl_t *before,const rapl_t *after)
{
  double total = 0.0;
  if(before->n == 0 || before->n != after->n)
    return NAN;
  for(int p = 0;p < before->n;p++)
  {
    double d = after->joules[p] - before->joules[p];
    if(d < 0.0)
      d += before->range[p]; // the counter wrapped around during the run
    total += d;
  }
  return total;
}


//
// machine name (Z1): "CPU model (N cores)"
//

static void machine_name(char *name,size_t size)
{
  char line[256],model[160] = "unknown CPU";
  FILE *fp = fopen("/proc/cpuinfo","r");
  if(fp != NULL)
  {
    while(fgets(line,sizeof(line),fp) != NULL)
      if(strncmp(line,"model name",10) == 0 || strncmp(line,"Model",5) == 0) // x86 / Raspberry Pi
      {
        char *v = strchr(line,':');
        if(v != NULL)
        {
          v += (v[1] == ' ') ? 2 : 1;
          v[strcspn(v,"\n")] = '\0';
          snprintf(model,sizeof(model),"%s",v);
          break;
        }
      }
    fclose(fp);
  }
  snprintf(name,size,"%s (%ld cores)",model,sysconf(_SC_NPROCESSORS_ONLN));
}


//
// one run: batches until `seconds` have passed
//

static u64_t bench_run(const engine_info_t *e,const search_job_t *job,double seconds,u64_t *counter,int *n_hits,double *elapsed)
{
  u64_t hits[16],attempts = 0;
  double t0 = now_seconds(),t;

  *n_hits = 0;
  do
  {
    *n_hits += e->fn(job,*counter,e->batch,hits,16);
    *counter += e->batch; // never search the same counters twice (also not in the next run)
    attempts += e->batch;
    t = now_seconds();
  }
  while(t - t0 < seconds);
  *elapsed = t - t0;
  return attempts;
}

static int compare_doubles(const void *a,const void *b)
{
  double x = *(const double *)a,y = *(const double *)b;
  if(isnan(x)) return isnan(y) ? 0 : 1; // NAN values go to the end
  if(isnan(y)) return -1;
  return (x > y) - (x < y);
}

static double median(double *v,int n)
{
  qsort(v,(size_t)n,sizeof(double),compare_doubles);
  return v[n / 2];
}


//
// bench(): the whole protocol; returns 0, or -1 if the CSV file could not be written
//

__attribute__((unused))
static int bench(const engine_info_t *e,const search_job_t *job,const char *file_name,double seconds,int repeats,
                 u64_t first,const char *label,const char *csv_name)
{
  double per_min[BENCH_MAX_REPEATS],per_joule[BENCH_MAX_REPEATS],watts[BENCH_MAX_REPEATS],elapsed;
  char machine[256],date[32];
  u64_t counter = first,attempts;
  int n_hits,status = 0;
  rapl_t r0,r1;
  time_t now = time(NULL);

  if(repeats < 1) repeats = 1;
  if(repeats > BENCH_MAX_REPEATS) repeats = BENCH_MAX_REPEATS;
  if(label == NULL) label = "";
  machine_name(machine,sizeof(machine));
  strftime(date,sizeof(date),"%Y-%m-%d %H:%M",localtime(&now));
  printf("benchmark: engine %s, %s (%d tail chunk%s), %d x %.0f s after %.0f s warm-up\n",e->name,file_name,
         job->n_tail_chunks,(job->n_tail_chunks == 1) ? "" : "s",repeats,seconds,BENCH_WARMUP_SECONDS);
  fflush(stdout);
  (void)bench_run(e,job,BENCH_WARMUP_SECONDS,&counter,&n_hits,&elapsed); // warm-up, not counted
  for(int r = 0;r < repeats;r++)
  {
    rapl_read(&r0);
    attempts = bench_run(e,job,seconds,&counter,&n_hits,&elapsed);
    rapl_read(&r1);
    double joules = rapl_joules(&r0,&r1);
    per_min[r] = 60.0 * (double)attempts / elapsed;
    per_joule[r] = (isnan(joules) || joules <= 0.0) ? NAN : (double)attempts / joules;
    watts[r] = (isnan(joules) || joules <= 0.0) ? NAN : joules / elapsed;
    printf("  run %d: %.4g attempts/min",r + 1,per_min[r]);
    if(!isnan(per_joule[r]))
      printf(", %.1f W, %.4g attempts/J",watts[r],per_joule[r]);
    printf("\n");
    fflush(stdout);
    if(csv_name != NULL)
    {
      FILE *fp = fopen(csv_name,"a");
      if(fp == NULL)
      {
        fprintf(stderr,"cannot write \"%s\" (does its folder exist?)\n",csv_name);
        status = -1;
      }
      else
      {
        if(ftell(fp) == 0) // new file: write the header first
          fprintf(fp,"date,label,machine,engine,file,tail_chunks,zero_bits,seconds,attempts,attempts_per_min,hits,energy_J,attempts_per_J\n");
        fprintf(fp,"%s,%s,\"%s\",%s,%s,%d,%d,%.3f,%llu,%.0f,%d,",date,label,machine,e->name,file_name,job->n_tail_chunks,
                job->zero_bits,elapsed,(unsigned long long)attempts,per_min[r],n_hits);
        if(isnan(per_joule[r]))
          fprintf(fp,"NA,NA\n");
        else
          fprintf(fp,"%.3f,%.0f\n",joules,per_joule[r]);
        fclose(fp);
      }
    }
  }
  double m = median(per_min,repeats),mj = median(per_joule,repeats),mw = median(watts,repeats);
  printf("machine:        %s%s%s\n",machine,(label[0] != '\0') ? ", label " : "",label);
  printf("attempts/min:   %.4g  (median of %d)\n",m,repeats);
  printf("attempts/s:     %.4g\n",m / 60.0);
  printf("expected time:  %.1f s per hit with %d zero bits\n",ldexp(1.0,job->zero_bits) / (m / 60.0),job->zero_bits);
  if(isnan(mj))
    printf("energy:         NA (RAPL counters not readable: sudo chmod a+r /sys/class/powercap/intel-rapl:*/energy_uj)\n");
  else
    printf("energy:         %.1f W, %.4g attempts/J  (whole CPU package, not only this program)\n",mw,mj);
  return status;
}

#endif
