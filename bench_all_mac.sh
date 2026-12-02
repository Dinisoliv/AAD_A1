#!/bin/bash
#
# AAD_A1 --- bench_all.sh for macOS (Apple silicon): every engine of this Mac on every format, appended to results.csv
#
# usage:  ./bench_all_mac.sh LABEL             e.g. ./bench_all_mac.sh m5-perf-ac
#         ./bench_all_mac.sh -n LABEL          dry run: print what would run and the estimated time, run nothing
#   SECONDS_PER_RUN=60 REPEATS=3 CSV=results.csv ./bench_all_mac.sh LABEL     (defaults shown; the report protocol)
#
# same protocol, labels and CSV as bench_all.sh (BA..BI there); what differs on macOS:
# BM1: no flock: the lock is a directory (mkdir is atomic), removed when the script ends
# BM2: no taskset and no way to pin a thread to a core on macOS: the 1-core engines run unpinned (a single busy thread
#      normally runs on a performance core); label LABEL-1P like the P-core runs of bench_all.sh
# BM3: machine state from pmset (AC power, Low Power Mode) and sysctl (load average); no RAPL/NVML, so energy is NA
# BM4: built with make METAL=1, and the GPU engine is metal (label LABEL-gpu)
# BM5: the whole run is kept awake with caffeinate (the Mac must not sleep in the middle of a measurement)
#

set -u
DRY=0
if [ "${1:-}" = "-n" ]; then DRY=1; shift; fi
if [ $# -ne 1 ]; then
  echo "usage: $0 [-n] LABEL      (e.g. $0 m5-perf-ac)" >&2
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

# BM1: one copy at a time
if [ $DRY = 0 ]; then
  if ! mkdir bench_all.lock.d 2>/dev/null; then
    echo "another bench_all_mac.sh is already running on this Mac (or remove bench_all.lock.d if it is left over)" >&2
    exit 1
  fi
  trap 'rmdir bench_all.lock.d' EXIT
  # BM5: keep the Mac awake while this script runs
  caffeinate -i -w $$ &
fi

say() { echo "$@" | tee -a "$LOG"; }

# BM3: the state of the machine
check_state() {
  say "== $(date '+%Y-%m-%d %H:%M')  bench_all_mac.sh $LABEL: ${REPEATS} x ${SECS} s per combination, CSV $CSV"
  pmset -g batt | grep -q "AC Power" && say "AC power: plugged in" || say "AC power: NOT plugged in (WARNING)"
  [ "$(pmset -g | awk '/lowpowermode/ { print $2 }')" = 1 ] && say "WARNING: Low Power Mode is on"
  say "load average: $(sysctl -n vm.loadavg | tr -d '{}') (1, 5, 15 min; should be well below 1 for clean runs)"
  others=$(pgrep -x 'sha1_search|sha1_mpi|sha1_client|search_tests' | tr '\n' ' ')
  [ -n "$others" ] && say "WARNING: other search programs are running (PIDs $others): the results will be too low"
  say "energy: NA (no RAPL / NVML on macOS)"
}

# BM4: build
build() {
  if [ $DRY = 1 ]; then return; fi
  make clean >/dev/null
  make METAL=1 sha1_search >>"$LOG" 2>&1 || { say "build of sha1_search failed (see $LOG)"; exit 1; }
}

have_engine() { case " $ENGINES " in *" $1 "*) return 0;; esac; return 1; }

# BF (bench_all.sh): rows already in the CSV for this label, engine and file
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
  sleep "$PAUSE"
  say "-- $(date '+%H:%M:%S') $l $e $f"
  "$@" 2>&1 | tee -a "$LOG" | grep -E "attempts/min:|energy|ERROR|error" | sed 's/^/   /'
}

check_state
build
if [ $DRY = 1 ]; then
  ENGINES="scalar neon armsha armsha_x2 armsha_x4 armsha_x8 omp_scalar omp omp_armsha metal"
else
  ENGINES=$(./sha1_search -e __list__ x 2>&1 | sed -n 's/.*available: //p')
fi
[ -n "$ENGINES" ] || ENGINES="scalar"
say "engines: $ENGINES"
B="-B $SECS -r $REPEATS -c $CSV"

# BM2: single-core engines, unpinned
for e in scalar neon armsha armsha_x2 armsha_x4 armsha_x8; do
  have_engine $e || continue
  for f in $FILES; do run "$LABEL-1P" $e $f ./sha1_search $B -m "$LABEL-1P" -e $e $f; done
done

# all cores, then the GPU (BM4)
for e in omp_scalar omp omp_armsha; do
  have_engine $e || continue
  for f in $FILES; do run "$LABEL-all" $e $f ./sha1_search $B -m "$LABEL-all" -e $e $f; done
done
if have_engine metal; then
  for f in $FILES; do run "$LABEL-gpu" metal $f ./sha1_search $B -m "$LABEL-gpu" -e metal $f; done
fi

todo=$((N_COMBOS - SKIPPED))
if [ $DRY = 1 ]; then
  echo "$N_COMBOS combinations, $SKIPPED already in $CSV, $todo to run:" \
       "about $(( todo * (SECS * REPEATS + 1 + PAUSE + 5) / 60 )) minutes"
else
  say "== $(date '+%Y-%m-%d %H:%M') done: $N_COMBOS combinations ($SKIPPED were already in $CSV); log: $LOG"
fi
