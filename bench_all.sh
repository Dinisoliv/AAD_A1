#!/bin/bash
#
# AAD_A1 --- every engine of this machine on every format, appended to results.csv (one command, report protocol)
#
# usage:  ./bench_all.sh LABEL             e.g. ./bench_all.sh ultra7-perf-ac
#         ./bench_all.sh -n LABEL          dry run: print what would run and the estimated time, run nothing
#   SECONDS_PER_RUN=60 REPEATS=3 CSV=results.csv ./bench_all.sh LABEL     (defaults shown; the report protocol)
#
# BA: before anything, the state of the machine is checked and printed (power profile, AC power, CPU load, RAPL and
#     NVML energy readable); a warning does not stop the script, but it is also written to the log
# BB: builds what is needed: sha1_search (with CUDA if nvcc and an NVIDIA GPU are found) and sha1_mpi (if mpicc and
#     a GPU: the GPU + CPU run)
# BC: single-core engines pinned with taskset to ONE core of each core type; core types are told apart by their
#     maximum clock (lscpu MAXMHZ: P-cores, E-cores, low-power E-cores on an Intel hybrid CPU), so the same script
#     works on any machine (a non-hybrid CPU simply has one type); every single-core engine on the fastest type, the
#     best SIMD (avx2) and SHA engine (shani_x2) also on the other types
# BD: all-cores engines (omp_*) not pinned; cuda; MPI GPU + CPU (-E cuda,omp_hybrid or cuda,omp)
# BE: the label says where it ran: LABEL-1P / LABEL-1E / LABEL-1LP (one core of that type), LABEL-all, LABEL-gpu,
#     LABEL-mpi; everything else (engine, file, machine, seconds, energy) is in the CSV columns as usual
# BF: resumable: a combination that already has REPEATS rows with its label, engine and file in the CSV is skipped,
#     so after an interruption the same command continues where it stopped
# BG: a 10 s pause before each combination (the CPU/GPU cool down a little: each one starts from the same state)
# BH: everything is also written to bench_LABEL.log (the screen output of every run)
# BI: only ONE copy may run (flock on bench_all.lock): two copies pin their engines to the SAME cores and each one
#     measures about half the real speed (this happened once: the command was started twice); also a warning if any
#     other sha1_search / sha1_mpi / sha1_client is running when it starts
#

set -u
DRY=0
if [ "${1:-}" = "-n" ]; then DRY=1; shift; fi
if [ $# -ne 1 ]; then
  echo "usage: $0 [-n] LABEL      (e.g. $0 ultra7-perf-ac)" >&2
  exit 1
fi
LABEL=$1
SECS=${SECONDS_PER_RUN:-60}
REPEATS=${REPEATS:-3}
CSV=${CSV:-results.csv}
LOG=bench_$LABEL.log
PAUSE=${PAUSE:-10}
FILES="examples/example_frame_001.ppm examples/deti_4_2_37_original.pdf examples/example_frame_001_original.png examples/example_frame_001.ppm.gz"
cd "$(dirname "$0")" || exit 1

# BI: one copy at a time (the lock is released automatically when this script ends, however it ends)
if [ $DRY = 0 ]; then
  exec 9>bench_all.lock
  if ! flock -n 9; then
    echo "another bench_all.sh is already running on this machine: stop it first (two copies halve each other's speed)" >&2
    exit 1
  fi
fi

say() { echo "$@" | tee -a "$LOG"; }

# BA: the state of the machine
check_state() {
  say "== $(date '+%Y-%m-%d %H:%M')  bench_all.sh $LABEL: ${REPEATS} x ${SECS} s per combination, CSV $CSV"
  [ -r /sys/firmware/acpi/platform_profile ] && say "power profile: $(cat /sys/firmware/acpi/platform_profile)"
  [ -r /sys/firmware/acpi/platform_profile ] && [ "$(cat /sys/firmware/acpi/platform_profile)" != "performance" ] &&
    say "WARNING: power profile is not 'performance'"
  for ac in /sys/class/power_supply/A*/online; do
    [ -r "$ac" ] && say "AC power: $( [ "$(cat "$ac")" = 1 ] && echo plugged in || echo 'NOT plugged in (WARNING)')"
  done
  say "load average: $(cut -d' ' -f1-3 /proc/loadavg) (1, 5, 15 min; should be well below 1 for clean runs)"
  others=$(pgrep -x 'sha1_search|sha1_mpi|sha1_client|search_tests' | tr '\n' ' ')
  [ -n "$others" ] && say "WARNING: other search programs are running (PIDs $others): the results will be too low"
  if cat /sys/class/powercap/intel-rapl:0/energy_uj >/dev/null 2>&1; then
    say "CPU energy (RAPL): readable"
  else
    say "WARNING: CPU energy (RAPL) not readable: sudo chmod a+r /sys/class/powercap/intel-rapl:*/energy_uj"
  fi
  command -v nvidia-smi >/dev/null && say "GPU: $(nvidia-smi --query-gpu=name,temperature.gpu,power.draw --format=csv,noheader)"
}

# BB: build
build() {
  if [ $DRY = 1 ]; then return; fi
  CUDA_FLAG=""
  if command -v nvcc >/dev/null 2>&1 && command -v nvidia-smi >/dev/null 2>&1; then CUDA_FLAG="CUDA=1"; fi
  make clean >/dev/null
  make $CUDA_FLAG sha1_search >>"$LOG" 2>&1 || { say "build of sha1_search failed (see $LOG)"; exit 1; }
  if command -v mpicc >/dev/null 2>&1; then make $CUDA_FLAG sha1_mpi >>"$LOG" 2>&1 || say "WARNING: sha1_mpi did not build"; fi
}

# the engines of this build (sha1_search lists them when asked for an unknown one)
have_engine() { case " $ENGINES " in *" $1 "*) return 0;; esac; return 1; }

# BC: one CPU per core type, fastest type first: "MAXMHZ CPU" pairs, the first CPU of each distinct maximum clock
core_types() {
  lscpu -e=CPU,MAXMHZ 2>/dev/null | awk 'NR>1 && $2 != "" { mhz=int($2); if(!(mhz in seen)) { seen[mhz]=$1; order[n++]=mhz } }
    END { for(i=0;i<n;i++) for(j=i+1;j<n;j++) if(order[j]>order[i]) { t=order[i]; order[i]=order[j]; order[j]=t }
          for(i=0;i<n;i++) print order[i], seen[order[i]] }'
}

# BF: rows already in the CSV for this label, engine and file
done_rows() {
  [ -r "$CSV" ] || { echo 0; return; }
  awk -F, -v l="$1" -v e="$2" -v f="$3" '$2==l && $4==e && $5==f { n++ } END { print n+0 }' "$CSV"
}

N_COMBOS=0
SKIPPED=0
run() { # run LABEL ENGINE FILE COMMAND...
  local l=$1 e=$2 f=$3; shift 3
  N_COMBOS=$((N_COMBOS + 1))
  if [ "$(done_rows "$l" "$e" "$f")" -ge "$REPEATS" ]; then
    SKIPPED=$((SKIPPED + 1))
    [ $DRY = 1 ] || say "-- skip (already in $CSV): $l $e $f"
    return
  fi
  if [ $DRY = 1 ]; then echo "  $*"; return; fi
  sleep "$PAUSE" # BG
  say "-- $(date '+%H:%M:%S') $l $e $f"
  "$@" 2>&1 | tee -a "$LOG" | grep -E "attempts/min:|energy|ERROR|error" | sed 's/^/   /'
}

check_state
build
ENGINES=$(./sha1_search -e __list__ x 2>&1 | sed -n 's/.*available: //p')
[ -n "$ENGINES" ] || ENGINES="scalar"
say "engines: $ENGINES"
TYPES=$(core_types)
[ -n "$TYPES" ] || TYPES="0 0"
say "core types (max MHz, CPU used): $(echo "$TYPES" | tr '\n' ';')"
B="-B $SECS -r $REPEATS -c $CSV"

# BC: single-core engines
first=1
names="P E LP"
i=0
while read -r mhz cpu; do
  i=$((i + 1)); t=$(echo $names | cut -d' ' -f$i); [ -n "$t" ] || t="T$i"
  if [ $first = 1 ]; then list="scalar avx avx2 shani shani_x2 shani_x4 armsha armsha_x2 armsha_x4 armsha_x8 neon"; first=0
  else list="avx2 shani_x2 neon armsha_x8"; fi
  for e in $list; do
    have_engine $e || continue
    for f in $FILES; do run "$LABEL-1$t" $e $f taskset -c "$cpu" ./sha1_search $B -m "$LABEL-1$t" -e $e $f; done
  done
done <<< "$TYPES"

# BD: all cores, GPU, MPI GPU + CPU
for e in omp_scalar omp omp_shani omp_hybrid omp_armsha; do
  have_engine $e || continue
  for f in $FILES; do run "$LABEL-all" $e $f ./sha1_search $B -m "$LABEL-all" -e $e $f; done
done
if have_engine cuda; then
  for f in $FILES; do run "$LABEL-gpu" cuda $f ./sha1_search $B -m "$LABEL-gpu" -e cuda $f; done
  if [ -x sha1_mpi ] || [ $DRY = 1 ]; then
    cpu_engine=omp; have_engine omp_hybrid && cpu_engine=omp_hybrid
    for f in $FILES; do
      run "$LABEL-mpi" mpi $f mpirun -np 2 --bind-to none ./sha1_mpi -E cuda,$cpu_engine $B -m "$LABEL-mpi" $f
    done
  fi
fi

todo=$((N_COMBOS - SKIPPED))
if [ $DRY = 1 ]; then
  echo "$N_COMBOS combinations, $SKIPPED already in $CSV, $todo to run:" \
       "about $(( todo * (SECS * REPEATS + 1 + PAUSE + 5) / 60 )) minutes"
else
  say "== $(date '+%Y-%m-%d %H:%M') done: $N_COMBOS combinations ($SKIPPED were already in $CSV); log: $LOG"
fi
