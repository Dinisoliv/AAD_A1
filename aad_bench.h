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
//         GPU:  NVIDIA NVML power of every GPU (nvmlDeviceGetPowerUsage, whole board) sampled every 100 ms and
//               summed into joules (Y2), read the same way, before and after each run; NVML is loaded at run
//               time (dlopen libnvidia-ml.so.1, it comes with the NVIDIA driver), so nothing changes in the build and
//               on a machine without an NVIDIA GPU it is simply "NA"; no root needed
//         CPU and GPU are reported separately, plus attempts per joule of CPU + GPU together (for GPU engines the CPU
//         still runs the host program, so the fair number for the report is the sum)
// machine (Z1): the CPU model from /proc/cpuinfo + the number of cores, plus a label chosen by the user (-m)
//
// requires: aad_search.h, aad_engines.h, <time.h>, <stdio.h>, <stdlib.h>, <string.h>, <unistd.h>
//

#ifndef AAD_BENCH
#define AAD_BENCH

#include <math.h>
#include <dlfcn.h>
#include <pthread.h>
#ifdef __APPLE__
# include <sys/sysctl.h> // machine_name(): the CPU model on macOS (there is no /proc/cpuinfo)
#endif

#define BENCH_WARMUP_SECONDS 1.0
#define BENCH_MAX_REPEATS   32
#define RAPL_MAX_PACKAGES    8
#define NVML_MAX_GPUS        8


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
// GPU energy: NVML through dlopen (only the 5 functions we need, with their documented prototypes)
//

typedef int (*nvml_init_t)(void);
typedef int (*nvml_count_t)(unsigned int *);
typedef int (*nvml_handle_t)(unsigned int,void **);
typedef int (*nvml_power_t)(void *,unsigned int *);
typedef int (*nvml_name_t)(void *,char *,unsigned int);

typedef struct
{
  int n;                                  // number of GPUs whose energy can be read; 0 = not available
  double joules[NVML_MAX_GPUS];
}
gpu_energy_t;

static int nvml_state = 0;                // 0 = not tried yet, 1 = working, -1 = not available
static unsigned int nvml_n_gpus = 0;
static void *nvml_gpu[NVML_MAX_GPUS];
static nvml_power_t nvml_power;
static nvml_name_t nvml_name;

static int nvml_open(void)
{
  if(nvml_state != 0)
    return nvml_state;
  nvml_state = -1;
  void *lib = dlopen("libnvidia-ml.so.1",RTLD_NOW);
  if(lib == NULL)
    return nvml_state;
  nvml_init_t init = (nvml_init_t)dlsym(lib,"nvmlInit_v2");
  nvml_count_t count = (nvml_count_t)dlsym(lib,"nvmlDeviceGetCount_v2");
  nvml_handle_t handle = (nvml_handle_t)dlsym(lib,"nvmlDeviceGetHandleByIndex_v2");
  nvml_power = (nvml_power_t)dlsym(lib,"nvmlDeviceGetPowerUsage");
  nvml_name = (nvml_name_t)dlsym(lib,"nvmlDeviceGetName");
  if(init == NULL || count == NULL || handle == NULL || nvml_power == NULL || nvml_name == NULL || init() != 0)
    return nvml_state;
  unsigned int n = 0;
  if(count(&n) != 0)
    return nvml_state;
  for(unsigned int i = 0;i < n && nvml_n_gpus < NVML_MAX_GPUS;i++)
  {
    unsigned int mw;
    if(handle(i,&nvml_gpu[nvml_n_gpus]) == 0 && nvml_power(nvml_gpu[nvml_n_gpus],&mw) == 0) // skip GPUs without it
      nvml_n_gpus++;
  }
  if(nvml_n_gpus > 0)
    nvml_state = 1;
  return nvml_state;
}

// Y2: the GPU energy is summed from power samples, not read from NVML's total energy counter: on the RTX 5060 Laptop
//     that counter is wrong (210-913 W while nvidia-smi and nvmlDeviceGetPowerUsage both say 10-40 W, and not even by
//     a fixed factor); a thread, started by the first gpu_energy_read(), reads the power of every GPU every
//     NVML_SAMPLE_MS and adds power x time (trapezoids) to a running total; gpu_energy_read() also takes a sample
//     itself, so the total is up to date at the moment of the reading (the edges of a run are not rounded to
//     NVML_SAMPLE_MS); to the callers it is still a counter of joules, read before and after a run
#define NVML_SAMPLE_MS 100

static pthread_mutex_t nvml_lock = PTHREAD_MUTEX_INITIALIZER;
static int nvml_sampling = 0;             // 0 = sampler not started, 1 = running, -1 = a reading failed (NA from then on)
static double nvml_joules[NVML_MAX_GPUS]; // joules summed since the sampler started
static double nvml_watts[NVML_MAX_GPUS];  // power at the last sample
static double nvml_last_time;             // time of the last sample (s)

static double nvml_time(void)
{
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC,&t);
  return (double)t.tv_sec + 1.0e-9 * (double)t.tv_nsec;
}

// one sample of every GPU (nvml_lock held)
static void nvml_sample(void)
{
  double now = nvml_time(),dt = now - nvml_last_time;
  for(unsigned int i = 0;i < nvml_n_gpus;i++)
  {
    unsigned int mw;
    if(nvml_power(nvml_gpu[i],&mw) != 0)
    {
      nvml_sampling = -1;
      return;
    }
    double w = 1.0e-3 * (double)mw; // milliwatts -> watts
    nvml_joules[i] += 0.5 * (nvml_watts[i] + w) * dt;
    nvml_watts[i] = w;
  }
  nvml_last_time = now;
}

static void *nvml_sampler(void *arg)
{
  struct timespec period = { 0,NVML_SAMPLE_MS * 1000000L };
  (void)arg;
  for(;;)
  {
    nanosleep(&period,NULL);
    pthread_mutex_lock(&nvml_lock);
    if(nvml_sampling == 1)
      nvml_sample();
    pthread_mutex_unlock(&nvml_lock);
  }
  return NULL;
}

static void gpu_energy_read(gpu_energy_t *g)
{
  g->n = 0;
  if(nvml_open() != 1)
    return;
  pthread_mutex_lock(&nvml_lock);
  if(nvml_sampling == 0)
  { // first reading: the first sample (no energy yet) and the sampler thread (it runs until the program ends)
    nvml_sampling = 1;
    nvml_last_time = nvml_time();
    nvml_sample();
    pthread_t thread;
    if(nvml_sampling == 1 && pthread_create(&thread,NULL,nvml_sampler,NULL) == 0)
      pthread_detach(thread);
    else
      nvml_sampling = -1;
  }
  else if(nvml_sampling == 1)
    nvml_sample();
  if(nvml_sampling == 1)
    for(unsigned int i = 0;i < nvml_n_gpus;i++)
      g->joules[g->n++] = nvml_joules[i];
  pthread_mutex_unlock(&nvml_lock);
}

// joules used by all GPUs between two readings, NAN if not available
static double gpu_joules(const gpu_energy_t *before,const gpu_energy_t *after)
{
  double total = 0.0;
  if(before->n == 0 || before->n != after->n)
    return NAN;
  for(int i = 0;i < before->n;i++)
    total += after->joules[i] - before->joules[i];
  return total;
}


//
// machine name (Z1): "CPU model (N cores)", plus " + GPU name" for each NVIDIA GPU found by NVML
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
#ifdef __APPLE__
  size_t model_size = sizeof(model);
  if(strcmp(model,"unknown CPU") == 0 && sysctlbyname("machdep.cpu.brand_string",model,&model_size,NULL,0) != 0)
    snprintf(model,sizeof(model),"unknown CPU");
#endif
  snprintf(name,size,"%s (%ld cores)",model,sysconf(_SC_NPROCESSORS_ONLN));
  if(nvml_open() == 1)
    for(unsigned int i = 0;i < nvml_n_gpus;i++)
    {
      char gpu[96];
      size_t used = strlen(name);
      if(nvml_name(nvml_gpu[i],gpu,(unsigned int)sizeof(gpu)) == 0 && used < size)
        snprintf(name + used,size - used," + %s",gpu);
    }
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
// CSV: the header of the current version; a file written by an older version (fewer columns) gets its first line
// replaced, so every row is read with the same column names (old rows simply have the new columns empty)
//

#define BENCH_CSV_HEADER "date,label,machine,engine,file,tail_chunks,zero_bits,seconds,attempts,attempts_per_min,hits," \
                         "energy_J,attempts_per_J,gpu_energy_J,attempts_per_J_gpu,attempts_per_J_cpu_gpu"

static void csv_upgrade_header(const char *csv_name)
{
  FILE *fp = fopen(csv_name,"r");
  if(fp == NULL)
    return;
  fseek(fp,0L,SEEK_END);
  long size = ftell(fp);
  rewind(fp);
  char *text = (size > 0) ? (char *)malloc((size_t)size + 1u) : NULL;
  if(text == NULL || fread(text,1,(size_t)size,fp) != (size_t)size)
  {
    fclose(fp);
    free(text);
    return;
  }
  fclose(fp);
  text[size] = '\0';
  char *rest = strchr(text,'\n');
  size_t first_len = (rest != NULL) ? (size_t)(rest - text) : (size_t)size;
  if(strncmp(text,"date,",5) == 0 && (first_len != strlen(BENCH_CSV_HEADER) || strncmp(text,BENCH_CSV_HEADER,first_len) != 0))
    if((fp = fopen(csv_name,"w")) != NULL)
    {
      fprintf(fp,"%s%s",BENCH_CSV_HEADER,(rest != NULL) ? rest : "\n");
      fclose(fp);
    }
  free(text);
}


//
// bench(): the whole protocol; returns 0, or -1 if the CSV file could not be written
//

__attribute__((unused))
static int bench(const engine_info_t *e,const search_job_t *job,const char *file_name,double seconds,int repeats,
                 u64_t first,const char *label,const char *csv_name)
{
  double per_min[BENCH_MAX_REPEATS],per_joule[BENCH_MAX_REPEATS],watts[BENCH_MAX_REPEATS],elapsed;
  double gpu_per_joule[BENCH_MAX_REPEATS],gpu_watts[BENCH_MAX_REPEATS],all_per_joule[BENCH_MAX_REPEATS];
  char machine[256],date[32];
  u64_t counter = first,attempts;
  int n_hits,status = 0;
  rapl_t r0,r1;
  gpu_energy_t g0,g1;
  time_t now = time(NULL);

  if(repeats < 1) repeats = 1;
  if(repeats > BENCH_MAX_REPEATS) repeats = BENCH_MAX_REPEATS;
  if(label == NULL) label = "";
  machine_name(machine,sizeof(machine));
  strftime(date,sizeof(date),"%Y-%m-%d %H:%M",localtime(&now));
  printf("benchmark: engine %s, %s (%d tail chunk%s), %d x %.0f s after %.0f s warm-up\n",e->name,file_name,
         job->n_tail_chunks,(job->n_tail_chunks == 1) ? "" : "s",repeats,seconds,BENCH_WARMUP_SECONDS);
  fflush(stdout);
  if(csv_name != NULL)
    csv_upgrade_header(csv_name);
  (void)bench_run(e,job,BENCH_WARMUP_SECONDS,&counter,&n_hits,&elapsed); // warm-up, not counted
  for(int r = 0;r < repeats;r++)
  {
    rapl_read(&r0);
    gpu_energy_read(&g0);
    attempts = bench_run(e,job,seconds,&counter,&n_hits,&elapsed);
    gpu_energy_read(&g1);
    rapl_read(&r1);
    double joules = rapl_joules(&r0,&r1),gjoules = gpu_joules(&g0,&g1);
    per_min[r] = 60.0 * (double)attempts / elapsed;
    per_joule[r] = (isnan(joules) || joules <= 0.0) ? NAN : (double)attempts / joules;
    watts[r] = (isnan(joules) || joules <= 0.0) ? NAN : joules / elapsed;
    gpu_per_joule[r] = (isnan(gjoules) || gjoules <= 0.0) ? NAN : (double)attempts / gjoules;
    gpu_watts[r] = (isnan(gjoules) || gjoules <= 0.0) ? NAN : gjoules / elapsed;
    all_per_joule[r] = (isnan(per_joule[r]) || isnan(gpu_per_joule[r])) ? NAN : (double)attempts / (joules + gjoules);
    printf("  run %d: %.4g attempts/min",r + 1,per_min[r]);
    if(!isnan(per_joule[r]))
      printf(", CPU %.1f W, %.4g attempts/J",watts[r],per_joule[r]);
    if(!isnan(gpu_per_joule[r]))
      printf(", GPU %.1f W, %.4g attempts/J",gpu_watts[r],gpu_per_joule[r]);
    if(!isnan(all_per_joule[r]))
      printf(", CPU+GPU %.4g attempts/J",all_per_joule[r]);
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
          fprintf(fp,"%s\n",BENCH_CSV_HEADER);
        fprintf(fp,"%s,%s,\"%s\",%s,%s,%d,%d,%.3f,%llu,%.0f,%d,",date,label,machine,e->name,file_name,job->n_tail_chunks,
                job->zero_bits,elapsed,(unsigned long long)attempts,per_min[r],n_hits);
        if(isnan(per_joule[r]))
          fprintf(fp,"NA,NA,");
        else
          fprintf(fp,"%.3f,%.0f,",joules,per_joule[r]);
        if(isnan(gpu_per_joule[r]))
          fprintf(fp,"NA,NA,");
        else
          fprintf(fp,"%.3f,%.0f,",gjoules,gpu_per_joule[r]);
        if(isnan(all_per_joule[r]))
          fprintf(fp,"NA\n");
        else
          fprintf(fp,"%.0f\n",all_per_joule[r]);
        fclose(fp);
      }
    }
  }
  double m = median(per_min,repeats),mj = median(per_joule,repeats),mw = median(watts,repeats);
  double gj = median(gpu_per_joule,repeats),gw = median(gpu_watts,repeats),aj = median(all_per_joule,repeats);
  printf("machine:        %s%s%s\n",machine,(label[0] != '\0') ? ", label " : "",label);
  printf("attempts/min:   %.4g  (median of %d)\n",m,repeats);
  printf("attempts/s:     %.4g\n",m / 60.0);
  printf("expected time:  %.1f s per hit with %d zero bits\n",ldexp(1.0,job->zero_bits) / (m / 60.0),job->zero_bits);
  if(isnan(mj))
    printf("energy:         NA (RAPL counters not readable: sudo chmod a+r /sys/class/powercap/intel-rapl:*/energy_uj)\n");
  else
    printf("energy:         %.1f W, %.4g attempts/J  (whole CPU package, not only this program)\n",mw,mj);
  if(!isnan(gj))
    printf("GPU energy:     %.1f W, %.4g attempts/J  (whole GPU board, NVML)\n",gw,gj);
  if(!isnan(aj))
    printf("CPU+GPU energy: %.1f W, %.4g attempts/J\n",mw + gw,aj);
  return status;
}

#endif
