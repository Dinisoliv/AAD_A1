#!/usr/bin/env python3
# AAD_A1 presentation: every number used by the slides, computed from results.csv, cuda_results/ and git log
# usage: python3 presentation/make_data.py      (writes presentation/data.json; run from the repository root)
#
# Medians of the 3 runs of each (label, engine, file), the same rule as docs/results.md. Numbers that exist only in
# the docs (browser, phones, CUDA steps) are copied from docs/group2.md and marked "from docs".
import csv, json, statistics as st, subprocess, collections

PPM, PDF, PNG, GZ = 'example_frame_001.ppm', 'deti_4_2_37_original.pdf', 'example_frame_001_original.png', 'example_frame_001.ppm.gz'
FORMATS = [('PPM', PPM), ('PDF', PDF), ('PNG', PNG), ('GZIP', GZ)]
HIT = 2 ** 32  # average attempts per 32-bit hit

def num(x):
    try: return float(x)
    except (TypeError, ValueError): return None

def load(path):
    g = collections.defaultdict(list)
    for r in list(csv.reader(open(path)))[1:]:
        if len(r) > 9: g[(r[1], r[3], r[4].split('/')[-1])].append(r)
    return g

G = load('results.csv')

def med(label, engine, file=PPM, col=9, g=G):
    rows = g.get((label, engine, file))
    if not rows: raise KeyError((label, engine, file))
    v = [num(r[col]) for r in rows if len(r) > col and num(r[col]) is not None]
    return st.median(v) if v else None

speed = lambda l, e, f=PPM: med(l, e, f, 9)
cpuJ = lambda l, e, f=PPM: med(l, e, f, 12)
gpuJ = lambda l, e, f=PPM: med(l, e, f, 14)
def fast_median(label, engine, file):  # omp_armsha on the M5: median of the fast runs only (docs/results.md)
    v = sorted(num(r[9]) for r in G[(label, engine, file)])
    return st.median([x for x in v if x > 0.5 * v[-1]])

D = {}

# 4. speed ladder: best engine of each machine, PPM
ladder = [
    ('Galaxy S24, browser (wasm_simd)', 3.82e9),                       # from docs (phones table)
    ('i7-1355U, browser (wasm_simd8)', 7.93e9),                        # from docs (Chrome, 12 workers)
    ('i7-1355U (omp_shani)', speed('i7-1355U-ac-balanced-all', 'omp_shani')),
    ('Apple M5 CPU (omp_armsha)', fast_median('m5-cool1-all', 'omp_armsha', PPM)),
    ('i7-12700H (omp_shani)', speed('i7-12700H-ac-perf-all', 'omp_shani')),
    ('Core Ultra 7 255H (omp_hybrid)', speed('ultra7-perf-ac-all', 'omp_hybrid')),
    ('i9-10940X (omp, AVX-512)', speed('i9-10940X-cpu', 'omp')),
    ('Apple M5 GPU (metal)', speed('m5-metal-fast', 'metal')),
    ('RTX 5060 Laptop (cuda)', speed('ultra7-perf-ac-gpu', 'cuda')),
    ('RTX 4090 (cuda)', speed('rtx4090-final', 'cuda')),
]
D['ladder'] = [{'name': n, 'apm': v, 'sec_per_hit': HIT / (v / 60)} for n, v in ladder]

# 5. one core, PPM: scalar / best SIMD / best SHA engine
D['one_core'] = {
    'cpus': ['i7-1355U', 'i7-12700H', 'Core Ultra 7', 'i9-10940X', 'Apple M5'],
    'scalar': [speed('i7-1355U-ac-balanced', 'scalar'), speed('i7-12700H-perf', 'scalar'),
               speed('ultra7-perf-ac-1P', 'scalar'), speed('i9-10940X-cpu', 'scalar'), speed('m5-ac-quiet-t1', 'omp_scalar')],
    'simd':   [speed('i7-1355U-ac-balanced-1P', 'avx2'), speed('i7-12700H-ac-perf-1P', 'avx2'),
               speed('ultra7-perf-ac-1P', 'avx2'), speed('i9-10940X-cpu', 'avx512f'), speed('m5-cool-1P', 'neon')],
    'simd_name': ['avx2', 'avx2', 'avx2', 'avx512f', 'neon'],
    'sha':    [speed('i7-1355U-ac-balanced-1P', 'shani_x2'), speed('i7-12700H-ac-perf-1P', 'shani_x2'),
               speed('ultra7-perf-ac-1P', 'shani_x2'), None, speed('m5-cool-1P', 'armsha_x8')],
    'sha_name': ['shani_x2', 'shani_x2', 'shani_x2', 'none (no SHA instructions)', 'armsha_x8'],
    'i9_avx2': speed('i9-10940X-cpu', 'avx2'),
}

# 6. OpenMP scaling (omp, PPM): speed-up over 1 thread
def scaling(prefix, threads, engine='omp'):
    base = speed(f'{prefix}1', engine)
    return [{'t': t, 'speedup': speed(f'{prefix}{t}', engine) / base} for t in threads]
D['scaling'] = {
    'i7-1355U (2P+8E)': scaling('i7-1355U-ac-balanced-t', [1, 2, 4, 6, 8, 12]),
    'i7-12700H (6P+8E)': scaling('i7-12700H-perf-scaling-t', [1, 2, 4, 8, 12, 16, 20]),
    'i9-10940X (14 cores)': scaling('i9-10940X-t', [1, 2, 4, 8, 14, 20, 28]),
    'Apple M5 (10 cores)': scaling('m5-ac-quiet-t', list(range(1, 11))),
}

# 7. SHA-NI vs AVX2 per core type (PPM), and all cores
D['core_types'] = [
    {'cpu': 'i7-1355U', 'type': 'P', 'avx2': speed('i7-1355U-ac-balanced-1P', 'avx2'), 'sha': speed('i7-1355U-ac-balanced-1P', 'shani_x2')},
    {'cpu': 'i7-1355U', 'type': 'E', 'avx2': speed('i7-1355U-ac-balanced-1E', 'avx2'), 'sha': speed('i7-1355U-ac-balanced-1E', 'shani_x2')},
    {'cpu': 'i7-12700H', 'type': 'P', 'avx2': speed('i7-12700H-ac-perf-1P', 'avx2'), 'sha': speed('i7-12700H-ac-perf-1P', 'shani_x2')},
    {'cpu': 'i7-12700H', 'type': 'E', 'avx2': speed('i7-12700H-ac-perf-1E', 'avx2'), 'sha': speed('i7-12700H-ac-perf-1E', 'shani_x2')},
    {'cpu': 'Ultra 7', 'type': 'P', 'avx2': speed('ultra7-perf-ac-1P', 'avx2'), 'sha': speed('ultra7-perf-ac-1P', 'shani_x2')},
    {'cpu': 'Ultra 7', 'type': 'E', 'avx2': speed('ultra7-perf-ac-1E', 'avx2'), 'sha': speed('ultra7-perf-ac-1E', 'shani_x2')},
    {'cpu': 'Ultra 7', 'type': 'LP', 'avx2': speed('ultra7-perf-ac-1LP', 'avx2'), 'sha': speed('ultra7-perf-ac-1LP', 'shani_x2')},
]
D['all_cores'] = [
    {'cpu': c, 'omp': speed(l, 'omp'), 'omp_shani': speed(l, 'omp_shani'), 'omp_hybrid': speed(l, 'omp_hybrid'),
     'J_omp': cpuJ(l, 'omp'), 'J_shani': cpuJ(l, 'omp_shani'), 'J_hybrid': cpuJ(l, 'omp_hybrid')}
    for c, l in [('i7-1355U (2P+8E)', None), ('i7-12700H (6P+8E)', 'i7-12700H-ac-perf-all'), ('Core Ultra 7 (6P+8E+2LP)', 'ultra7-perf-ac-all')]
    if l is not None]
D['all_cores'].insert(0, {'cpu': 'i7-1355U (2P+8E)',
    'omp': speed('i7-1355U-ac-balanced', 'omp'), 'omp_shani': speed('i7-1355U-ac-balanced-all', 'omp_shani'),
    'omp_hybrid': speed('i7-1355U-ac-balanced-all', 'omp_hybrid'), 'J_omp': cpuJ('i7-1355U-ac-balanced', 'omp'),
    'J_shani': cpuJ('i7-1355U-ac-balanced-all', 'omp_shani'), 'J_hybrid': cpuJ('i7-1355U-ac-balanced-all', 'omp_hybrid')})

# 8. format comparison: speed of each format relative to PPM, same engine and machine
fmt_rows = [
    ('i7-1355U, omp (AVX2)', 'i7-1355U-ac-balanced', 'omp'),
    ('i7-1355U, omp_shani', 'i7-1355U-ac-balanced-all', 'omp_shani'),
    ('i7-12700H, omp_shani', 'i7-12700H-ac-perf-all', 'omp_shani'),
    ('Ultra 7, omp_hybrid', 'ultra7-perf-ac-all', 'omp_hybrid'),
    ('i9-10940X, omp (AVX-512)', 'i9-10940X-cpu', 'omp'),
    ('Apple M5, omp (NEON)', None, 'omp'),
    ('RTX 5060 Laptop, cuda', 'ultra7-perf-ac-gpu', 'cuda'),
]
D['formats'] = []
for name, label, eng in fmt_rows:
    if label is None:  # M5 cool runs: PPM/PDF in m5-cool-all, PNG/GZIP redone in m5-cool1-all
        v = [speed('m5-cool-all', 'omp', PPM), speed('m5-cool-all', 'omp', PDF), speed('m5-cool1-all', 'omp', PNG), speed('m5-cool1-all', 'omp', GZ)]
    else:
        v = [speed(label, eng, f) for _, f in FORMATS]
    D['formats'].append({'name': name, 'apm': v, 'rel': [x / v[0] for x in v]})
# RTX 4090: final kernel (PPM, PDF) + PNG/GZIP after the late digits (same kernel, 2026-11-25)
v = [speed('rtx4090-final', 'cuda', PPM), speed('rtx4090-final', 'cuda', PDF), speed('rtx4090-late-digits', 'cuda', PNG), speed('rtx4090-late-digits', 'cuda', GZ)]
D['formats'].append({'name': 'RTX 4090, cuda', 'apm': v, 'rel': [x / v[0] for x in v]})

# 3. late digits: before / after (from docs)
D['late_digits'] = [
    {'what': 'PNG CRC tables (omp, Ultra 7)', 'before': 1.03e10, 'after': 1.45e10},  # docs/group2.md (PNG front-end row)
    {'what': 'Late digits, PNG (cuda, RTX 5060)', 'before': 4.48e11, 'after': 4.67e11},   # docs/results.md (rtx5060-before/after)
    {'what': 'Late digits, GZIP (cuda, RTX 5060)', 'before': 4.71e11, 'after': 4.99e11},
]

# 9. CUDA steps (from docs/group2.md, measured back to back) and power-limit sweep (cuda_results/power.csv)
D['cuda_steps'] = [('v1 first engine', 1.788e12), ('v2 tuned', 1.832e12), ('v3 fast kernel', 1.892e12),
                   ('v4 per-thread NK', 1.978e12), ('C window counter', 2.466e12), ('final', 2.501e12)]
P = load('cuda_results/power.csv')
sweep = []
for w in [450, 400, 350, 300, 250, 200]:
    sweep.append({'W': w, 'apm': med(f'rtx4090-{w}W', 'cuda', PPM, 9, P), 'J': med(f'rtx4090-{w}W', 'cuda', PPM, 14, P)})
for s in sweep:
    s['speed_pct'] = 100 * s['apm'] / sweep[0]['apm']; s['J_pct'] = 100 * s['J'] / sweep[0]['J']
D['power_sweep'] = sweep

# 10. energy, PPM: attempts/J and joules per 32-bit hit (CPU package or GPU board, as measured)
energy = [
    ('i7-1355U scalar (1 core)', cpuJ('i7-1355U-ac-balanced', 'scalar'), 'CPU'),
    ('i7-1355U avx2 (1 core)', cpuJ('i7-1355U-ac-balanced', 'avx2'), 'CPU'),
    ('i7-1355U omp', cpuJ('i7-1355U-ac-balanced', 'omp'), 'CPU'),
    ('i7-1355U omp, battery', cpuJ('i7-1355U-battery-balanced', 'omp'), 'CPU'),
    ('i7-12700H omp_shani', cpuJ('i7-12700H-ac-perf-all', 'omp_shani'), 'CPU'),
    ('i7-1355U omp_shani', cpuJ('i7-1355U-ac-balanced-all', 'omp_shani'), 'CPU'),
    ('Ultra 7 omp_hybrid', cpuJ('ultra7-perf-ac-all', 'omp_hybrid'), 'CPU'),
    ('RTX 4090 cuda', gpuJ('rtx4090-final', 'cuda'), 'GPU'),
    ('RTX 5060 Laptop cuda', gpuJ('ultra7-perf-ac-gpu', 'cuda'), 'GPU'),
    ('Apple M5 GPU metal', 1.37e8, 'GPU'),  # from docs (PROGRESS headline, macOS powermetrics)
]
D['energy'] = [{'name': n, 'apj': v, 'J_per_hit': HIT / v, 'meter': m} for n, v, m in energy]
D['power_modes'] = [
    {'mode': m, 'apm': speed(l, 'omp'), 'W': med(l, 'omp', PPM, 11) / med(l, 'omp', PPM, 7), 'apj': cpuJ(l, 'omp')}
    for m, l in [('AC, Performance', 'i7-1355U-ac-performance'), ('AC, Balanced', 'i7-1355U-ac-balanced'),
                 ('AC, Power Saver', 'i7-1355U-ac-powersaver'), ('Battery, Balanced', 'i7-1355U-battery-balanced')]]

# 11. MPI on one machine: GPU rank + CPU rank vs GPU alone (PPM)
D['mpi'] = [
    {'machine': 'RTX 4090 server', 'alone': speed('rtx4090-final', 'cuda'),
     'gpu_rank': speed('rtx4090-mpi-rank0', 'cuda'), 'cpu_rank': speed('rtx4090-mpi-rank1', 'omp'), 'total': speed('rtx4090-mpi', 'mpi')},
    {'machine': 'Ultra 7 + RTX 5060', 'alone': speed('ultra7-perf-ac-gpu', 'cuda'),
     'gpu_rank': speed('ultra7-perf-ac-mpi-rank0', 'cuda'), 'cpu_rank': speed('ultra7-perf-ac-mpi-rank1', 'omp_hybrid'), 'total': speed('ultra7-perf-ac-mpi', 'mpi')},
]

# 12. browser (from docs/group2.md): Chrome scaling on the i7-1355U and phones
D['browser_scaling'] = {'workers': [1, 2, 4, 6, 8, 12], 'apm': [1.19e9, 2.37e9, 3.84e9, 5.33e9, 6.82e9, 7.87e9], 'native_omp': speed('laptop-native', 'omp')}  # same day as the browser runs
D['browsers'] = [('i7-1355U, Chrome (12 workers)', 3.74e9, 7.93e9), ('i7-1355U, Firefox (12 workers)', 3.37e9, 7.85e9),
                 ('Galaxy S24', 2.56e9, 3.82e9), ('Galaxy S24, power saving', 2.23e9, 2.93e9),
                 ('Nothing Phone (1)', 1.72e9, 2.30e9), ('iPhone (Safari)', 5.12e7, 8.52e7)]

# 13. compilers: avx2 on 1 P-core, PPM
D['compilers'] = []
for build in ['gcc_O2', 'gcc_O3', 'clang_O2', 'clang_O3']:
    a = speed(f'i7-1355U-1P-{build}', 'avx2')
    b = speed('i7-12700H-ac-perf-1P', 'avx2') if build == 'gcc_O3' else speed(f'i7-12700H-ac-perf-1P-{build}', 'avx2')
    D['compilers'].append({'build': build.replace('_', ' -'), 'i7-1355U': a, 'i7-12700H': b})

# 14. M5 heat: started cool vs inside the 2 h run (m5-perf-ac), PPM
D['m5_heat'] = [
    {'engine': 'neon (1 core)', 'cool': speed('m5-cool-1P', 'neon'), 'hot': speed('m5-perf-ac-1P', 'neon')},
    {'engine': 'armsha_x8 (1 core)', 'cool': speed('m5-cool-1P', 'armsha_x8'), 'hot': speed('m5-perf-ac-1P', 'armsha_x8')},
    {'engine': 'omp (10 cores)', 'cool': speed('m5-cool-all', 'omp'), 'hot': speed('m5-perf-ac-all', 'omp')},
    {'engine': 'omp_armsha (10 cores)', 'cool': fast_median('m5-cool1-all', 'omp_armsha', PPM), 'hot': speed('m5-perf-ac-all', 'omp_armsha')},
    {'engine': 'metal (GPU)', 'cool': speed('m5-metal-fast', 'metal'), 'hot': speed('m5-perf-ac-gpu', 'metal')},
]

# 15. commits per person per week (git log, merges excluded)
who = {'dinisoliv': 'Dinis', 'Rafael Ferreira': 'Rafael', 'Guilherme Goulart': 'Guilherme', 'AndreSilva-ct': 'André'}
log = subprocess.run(['git', 'log', '--no-merges', '--format=%an|%ad', '--date=format:%G-W%V'], capture_output=True, text=True).stdout.split('\n')
weeks = collections.defaultdict(collections.Counter)
for line in filter(None, log):
    a, w = line.split('|'); weeks[w][who.get(a, a)] += 1
D['commits'] = {'weeks': sorted(weeks), 'people': ['Rafael', 'Guilherme', 'André', 'Dinis'],
                'counts': {p: [weeks[w][p] for w in sorted(weeks)] for p in ['Rafael', 'Guilherme', 'André', 'Dinis']}}

json.dump(D, open('presentation/data.json', 'w'), indent=1)
print('presentation/data.json written')
