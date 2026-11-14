# AAD_A1 — Work Plan

Goal: modify PDF, PNG, PPM and one extra file so their SHA1 ends in 32 zero bits,
using several processing solutions, and measure attempts/min (+ energy) for each.

**Done (all tasks):** code builds without warnings, every hit passes `sha1sum` (ends in `00000000`),
modified file still opens, attempts/min recorded.

---

## Common part

| Task | Description | Done when |
|---|---|---|
| Engine interface + `write_nonce` | Shared contract for all engines (midstate + tail template + counter range → hits); nonce writer usable on CPU and GPU | Agreed and committed as a header |
| Scalar engine | Single-core baseline: midstate, search loop, H4 test | Finds a hit on a PPM |
| File I/O core | Read file, build template, SHA1 padding, write output | Template + midstate match `sha1sum` of the unmodified file |
| Benchmark harness | Fixed-time run, attempts/min and energy output; format of choice | Same output used by every engine |
| Correctness tests | Known cases + `sha1sum` check, reusable for any engine | Runs against any engine |
| Build setup | Makefile targets and flags per engine and platform | All targets build on both machines |

---

## Group 1 — CPU SIMD line

| Task | Type | Description | Done when |
|---|---|---|---|
| PDF front-end | mandatory | Comment nonce before `startxref`; nonce format/length free | Valid PDF with hit |
| PPM front-end | mandatory | Nonce in pixel LSBs; number of pixels/bits free | Valid PPM with hit |
| SIMD engine AVX / NEON | mandatory | 4-lane version; vector extensions or intrinsics | Hit found, speedup vs scalar measured |
| SIMD engine AVX2 / AVX-512 | optional | 8/16-lane versions, if hardware available | Hit found, speedup vs AVX measured |
| OpenMP | recommended | Multi-core on top of SIMD; work split strategy free | Scaling curve vs number of threads |
| Server + clients | recommended | Work distribution over the network; any client device (PCs, GPUs, phones, Pi, browsers); protocol free | ≥ 2 clients share work, hit reported |
| Other framework | optional | Any extra framework: OpenCL, ROCm/HIP, Metal, oneAPI/SYCL, ISPC… | Hit found, compared with the closest engine |
| Energy — CPU | recommended | RAPL, wall meter, or any available method | Attempts/J for CPU engines |

## Group 2 — GPU line

| Task | Type | Description | Done when |
|---|---|---|---|
| PNG front-end | mandatory | `tEXt` chunk near the end + CRC updated per attempt | `parse_png` shows good CRC, hit found |
| Extra file type front-end | mandatory | Any format with room for a nonce (type TBD) | Valid file with hit |
| CUDA engine | mandatory | One candidate per thread, hits via `storage_area` + `atomicAdd` | Hit found on all formats |
| CUDA tuning | recommended | Grid/block size, work per thread, other optimizations free | Best config documented |
| MPI | recommended | Multi-process / multi-machine; any engine inside each rank | Runs on ≥ 2 processes/machines |
| WebAssembly ± SIMD | recommended / optional | Browser version; toolchain free; can act as a client | Runs in browser, attempts/min measured |
| SHA hardware instructions | optional | SHA-NI (x86) or ARM SHA, whichever is available | Hit found, compared with SIMD |
| Energy — GPU | recommended | NVML / `nvidia-smi`, wall meter, or any available method | Attempts/J for GPU engines |

---

## Unassigned

| Task | Type | Description | Done when |
|---|---|---|---|
| Phones | recommended | Any route: WASM in browser, native build, client of the server | Attempts/min recorded |
| Raspberry Pi | recommended | Any route: scalar, NEON, client of the server | Attempts/min recorded |

---

## Results & metrics

The core of the work is **comparing results**, not only writing the engines: across parallelism strategies, machines and power modes.

| Dimension | Examples |
|---|---|
| Strategy | scalar, SIMD widths, OpenMP threads, CUDA configs, MPI/clients, WASM, SHA instructions, other frameworks |
| Machine | desktops, laptops, GPUs, phones, Raspberry Pi, any other device available |
| Power mode | AC vs battery, performance vs power-saver, turbo on/off, GPU power limits |

| Metric | Meaning |
|---|---|
| Attempts/min (required) | Throughput; base for everything else |
| Speedup / efficiency | vs scalar; vs ideal lanes × cores |
| Expected time per file | 2³² / attempts per second |
| Power, attempts/J | Energy efficiency |
| Cycles/attempt (optional) | Compares engines independently of clock |

Rules: same benchmark protocol for every run (warm-up, fixed time, repeats, median), and record machine, flags and power mode with each result.

---

## Cross-learning

- Weekly review of each other's SIMD / CUDA code.
- Each group runs its own formats on the other group's engine.

---

## Ideas (super extras, not committed)

- **Self-referential:** presentation PDF and submitted ZIP with hash ending in `00000000`; an image that displays its own last 8 hex digits.
- **Harder searches:** 36/40/48 zero bits (estimate time per device); vanity endings (`c0ffee00`); SHA1 and SHA-256 both ending in zeros.
- **Live & visual:** live dashboard of clients and attempts/s; "donate your browser" WASM page; luck histogram vs geometric curve; throttling timeline.
- **Media:** movie with own footage or GIF; WAV song with zero-ending hash.
- **Compilers:** gcc vs clang, `-O2`/`-O3`, `-march` flags on the same engine.
