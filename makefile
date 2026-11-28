#
# Tomás Oliveira e Silva,  September 2026
#
# Arquiteturas de Alto Desempenho 2026/2027
#
# makefile for the first practical assignment A1 (2026/2027)
#
# makefile automatic variables:
#   $@ is the name of the target
#   $< is the name of the first prerequisite
#   $^ is the list of names of all prerequisites (without duplicates)
#

#
# CUDA installation directory --- /usr/local/cuda or $(CUDA_HOME)
#

CUDA_DIR = /usr/local/cuda


#
# OpenCL installation directory (for a NVidia graphics card, sama as CUDA)
#

OPENCL_DIR = $(CUDA_DIR)


#
# CUDA device architecture
#
#   GeForce GTX 1660 Ti --------------------------------------- sm_75
#   RTX A2000 Ada --------------------------------------------- sm_86
#   RTX A6000 Ada --------------------------------------------- sm_86
#   RTX 4070 -------------------------------------------------- sm_89
#   NVIDIA RTX PRO 6000 Blackwell Max-Q Workstation Edition --- sm_120
#

#   RTX 4090 -------------------------------------------------- sm_89
#   RTX 5090 -------------------------------------------------- sm_120 (needs CUDA >= 12.8)
#
# default: the architecture of the first GPU of this machine (nvidia-smi), sm_75 if there is none (e.g. building on a
# laptop); override per machine without editing: make CUDA_ARCH=sm_89 ...  or  export CUDA_ARCH=sm_89
# (recursive variables, so nvidia-smi only runs when a CUDA rule needs the value)
CUDA_ARCH_DETECTED = $(shell nvidia-smi --query-gpu=compute_cap --format=csv,noheader 2>/dev/null | head -n 1 | tr -d ' .')
CUDA_ARCH ?= $(if $(CUDA_ARCH_DETECTED),sm_$(CUDA_ARCH_DETECTED),sm_75)

# the search kernel file holds machine code (SASS) for every architecture in CUDA_ARCHS plus PTX for the first one,
# which the driver compiles at load time for any newer GPU (so one file runs on e.g. sm_89 and sm_120); default: only
# CUDA_ARCH.  For several GPU models from one build:  make CUDA_ARCHS="sm_86 sm_89 sm_120" ...
CUDA_ARCHS ?= $(CUDA_ARCH)
CUDA_FIRST_ARCH = $(subst sm_,,$(firstword $(CUDA_ARCHS)))
NVCC_GENCODE = $(foreach a,$(subst sm_,,$(CUDA_ARCHS)),-gencode arch=compute_$(a),code=sm_$(a)) \
               -gencode arch=compute_$(CUDA_FIRST_ARCH),code=compute_$(CUDA_FIRST_ARCH)


#
# AAD_A1 search programs (common part, step 8)
#
#   make                 build sha1_search, search_tests and sha1_file (the first target is the default one)
#   make test            build and run the correctness tests (run after every change and for every new engine)
#   make bench LABEL=x   3 x 60 s benchmark of ENGINE (default scalar) on BENCH_FILE, appended to results.csv
#                        e.g.  make bench LABEL=thinkpad ENGINE=scalar BENCH_FILE=examples/example_frame_001.ppm
#   make clean           remove every compiled program
#   make sha1_mpi        build the MPI search program (needs mpicc); make mpi_test runs its test mode with 3 ranks
#
# SEARCH_CFLAGS: the same strict flags as the teacher's programs; an engine that needs more (OpenMP: -fopenmp)
#                adds them here, in one place
# SEARCH_HEADERS: every header our programs include, so changing any of them rebuilds the programs
#

SEARCH_CFLAGS  = -march=native -Wall -Wextra -Wshadow -Werror -O3 -fopenmp

# macOS (Apple clang has no -fopenmp): OpenMP through Homebrew libomp if installed (brew install libomp),
# otherwise built without it (the omp engines are then simply not registered); Linux flags above are unchanged
ifeq ($(shell uname -s),Darwin)
# Apple ARM: clang's -march=native means plain armv8 (no crypto extension, so no armsha* engines); -mcpu=native is the real CPU
ifeq ($(shell uname -m),arm64)
SEARCH_CFLAGS := $(subst -march=native,-mcpu=native,$(SEARCH_CFLAGS))
endif
LIBOMP_DIR    = $(firstword $(wildcard /opt/homebrew/opt/libomp /usr/local/opt/libomp))
ifneq ($(LIBOMP_DIR),)
SEARCH_CFLAGS := $(subst -fopenmp,-Xpreprocessor -fopenmp -I$(LIBOMP_DIR)/include,$(SEARCH_CFLAGS))
SEARCH_LDLIBS  = -L$(LIBOMP_DIR)/lib -lomp
else
SEARCH_CFLAGS := $(filter-out -fopenmp,$(SEARCH_CFLAGS))
endif
endif
SEARCH_LIBS    = -lm $(SEARCH_LDLIBS)
SEARCH_HEADERS = aad_data_types.h aad_sha1.h aad_sha1_cpu.h aad_png_crc.h aad_search.h aad_file_core.h \
                 aad_formats.h aad_engines.h aad_engine_scalar.h aad_engine_simd.h aad_engine_openmp.h aad_engine_shani.h \
                 aad_engine_wasm.h \
                 aad_bench.h aad_ppm.h aad_net.h makefile

# CUDA engine in sha1_search / search_tests: make CUDA=1 ...  (or export CUDA=1 on the GPU machine)
# after switching CUDA on or off, run make clean first (the programs are not rebuilt automatically)
# per GPU (cuda_tune finds the values): make CUDA=1 CUDA_PER_THREAD=1024 CUDA_BATCH=33554432 ...
CUDA_PARAMS = $(if $(CUDA_PER_THREAD),-DCUDA_PER_THREAD=$(CUDA_PER_THREAD)u) $(if $(CUDA_BATCH),-DCUDA_BATCH=$(CUDA_BATCH)ull)
ifdef CUDA
SEARCH_CFLAGS  += -DAAD_CUDA -I$(CUDA_DIR)/include $(CUDA_VFLAGS) $(CUDA_PARAMS)
SEARCH_LIBS    += -lcuda
SEARCH_HEADERS += aad_engine_cuda.h aad_cuda_utilities.h search_cuda_kernel.cubin
endif

# Metal engine (Group 1, other framework), macOS only: make METAL=1 ...  (MTD; run make clean after switching it on or off)
# the kernel is compiled when the engine starts, from aad_search_metal_kernel.metal + aad_data_types.h + aad_sha1.h (MTA, MTC)
ifdef METAL
SEARCH_CFLAGS  += -DAAD_METAL
SEARCH_LIBS    += aad_engine_metal.o -framework Metal -framework Foundation
SEARCH_HEADERS += aad_engine_metal.h aad_engine_metal.o
endif

LABEL      = $(shell hostname)
ENGINE     = scalar
BENCH_FILE = examples/example_frame_001.ppm
THREADS    = 1 2 4 6 8 10 12 14 16 18 20

.PHONY:	all test bench scaling clean mpi_test cuda_resources cuda_blocks cuda_variants wasm wasm_serve wasm_test

all:	sha1_search search_tests sha1_file sha1_server sha1_client

sha1_search:	sha1_search.c $(SEARCH_HEADERS)
	cc $(SEARCH_CFLAGS) $< -o $@ $(SEARCH_LIBS)

search_tests:	search_tests.c $(SEARCH_HEADERS)
	cc $(SEARCH_CFLAGS) $< -o $@ $(SEARCH_LIBS)

# Metal engine host code (Objective-C), only used by make METAL=1
aad_engine_metal.o:	aad_engine_metal.m aad_engine_metal.h aad_search.h aad_png_crc.h aad_data_types.h makefile
	cc -fobjc-arc -Wall -Wextra -Wshadow -Werror -O2 -c $< -o $@

# server + clients (Group 1): ./sha1_server FILE on one machine, ./sha1_client -e ENGINE HOST on any number of others
sha1_server:	sha1_server.c $(SEARCH_HEADERS)
	cc $(SEARCH_CFLAGS) $< -o $@ $(SEARCH_LIBS)

sha1_client:	sha1_client.c $(SEARCH_HEADERS)
	cc $(SEARCH_CFLAGS) $< -o $@ $(SEARCH_LIBS)

# MPI (Group 2): mpirun -np P [--bind-to none] ./sha1_mpi -e ENGINE FILE; needs mpicc (Open MPI or MPICH), so it is
# not part of make all; make mpi_test runs the MPI test mode with 3 ranks on every example file (every engine), then
# once with a different engine per rank (-E MPI_MIX; e.g. make mpi_test MPI_MIX=cuda,omp on the GPU machine)
MPI_RANKS = 3
MPI_MIX   = scalar,omp_scalar
sha1_mpi:	sha1_mpi.c $(SEARCH_HEADERS)
	mpicc $(SEARCH_CFLAGS) $< -o $@ $(SEARCH_LIBS)

mpi_test:	sha1_mpi
	for f in examples/example_frame_001.ppm examples/deti_4_2_37_original.pdf examples/example_frame_001_original.png \
	         examples/example_frame_001.ppm.gz; do mpirun -np $(MPI_RANKS) --oversubscribe ./sha1_mpi -T $$f || exit 1; done
	mpirun -np $(MPI_RANKS) --oversubscribe ./sha1_mpi -T -E $(MPI_MIX) examples/example_frame_001_original.png

sha1_file:	sha1_file.c aad_data_types.h aad_sha1.h aad_sha1_cpu.h aad_file_core.h makefile
	cc $(SEARCH_CFLAGS) $< -o $@ $(SEARCH_LDLIBS)

test:	search_tests
	./search_tests

bench:	sha1_search
	./sha1_search -B 60 -r 3 -m $(LABEL) -e $(ENGINE) -c results.csv $(BENCH_FILE)

# OpenMP scaling curve: make scaling LABEL=x [ENGINE=omp] [THREADS="1 2 4"]; the thread count goes into the label
scaling:	ENGINE = omp
scaling:	sha1_search
	for n in $(THREADS); do OMP_NUM_THREADS=$$n ./sha1_search -B 20 -r 3 -m $(LABEL)-t$$n -e $(ENGINE) -c results.csv $(BENCH_FILE) || exit 1; done


#
# CUDA engine (group 2), built on the GPU machine:  make cuda_step1 && ./cuda_step1
#

search_cuda_kernel.cubin:	aad_search_cuda_kernel.cu aad_search.h aad_sha1.h aad_data_types.h makefile
	nvcc $(NVCC_GENCODE) $(NVCC_TUNE_FLAGS) --compiler-options -O2,-Wall,-Wextra -I$(CUDA_DIR)/include --fatbin $< -o $@

cuda_step1:	cuda_step1.c search_cuda_kernel.cubin $(SEARCH_HEADERS) aad_cuda_utilities.h
	cc $(SEARCH_CFLAGS) -I$(CUDA_DIR)/include $< -o $@ -lcuda $(SEARCH_LIBS)

cuda_step2:	cuda_step2.c search_cuda_kernel.cubin $(SEARCH_HEADERS) aad_cuda_utilities.h
	cc $(SEARCH_CFLAGS) -I$(CUDA_DIR)/include $< -o $@ -lcuda $(SEARCH_LIBS)

# step 4, tuning: make cuda_tune && ./cuda_tune [FILE] [SECONDS] [CSV|-] [quick]
cuda_tune:	cuda_tune.c search_cuda_kernel.cubin $(SEARCH_HEADERS) aad_engine_cuda.h aad_cuda_utilities.h
	cc $(SEARCH_CFLAGS) $(CUDA_TUNE_FLAGS) -I$(CUDA_DIR)/include $< -o $@ -lcuda $(SEARCH_LIBS)

# step 6, block size x register limit: rebuilds the kernel and cuda_tune for every pair, one line each
#   CUDA_BLOCK=N  threads per block (RECOMENDED_CUDA_BLOCK_SIZE, the kernel AND the host must agree)
#   CUDA_REGS=R   at most R registers per thread (nvcc -maxrregcount; 0 = no limit): fewer registers = more blocks
#                 per SM, but values that do not fit go to (slow) local memory
#   only for this sweep: at the end the files are removed, so the next make rebuilds the normal kernel
CUDA_BLOCKS     = 64 128 256 512 1024
CUDA_REGS_LIST  = 0 96 80 64
CUDA_TUNE_FLAGS = $(if $(CUDA_BLOCK),-DRECOMENDED_CUDA_BLOCK_SIZE=$(CUDA_BLOCK))
NVCC_TUNE_FLAGS = $(if $(CUDA_BLOCK),-DRECOMENDED_CUDA_BLOCK_SIZE=$(CUDA_BLOCK)) $(if $(filter-out 0,$(CUDA_REGS)),-maxrregcount=$(CUDA_REGS)) $(CUDA_VFLAGS)

cuda_blocks:
	for b in $(CUDA_BLOCKS); do for r in $(CUDA_REGS_LIST); do \
	  rm -f search_cuda_kernel.cubin cuda_tune; \
	  $(MAKE) -s cuda_tune CUDA_BLOCK=$$b CUDA_REGS=$$r > /dev/null || exit 1; \
	  printf "max registers %-3s " $$r; ./cuda_tune $(BENCH_FILE) 3 - quick | grep -v initialize_cuda || exit 1; \
	done; done; rm -f search_cuda_kernel.cubin cuda_tune

# step 7, experiments: make cuda_variants [VARIANT_SECONDS=10]
#   rebuilds the kernel, search_tests and cuda_tune for every variant of B and D (CUDA_VFLAGS, see
#   aad_search_cuda_kernel.cu; BD = both, the default),
#   checks it (search_tests: same hits as scalar) and prints one cuda_tune quick line;
#   base is measured first and last, so the difference between the two shows the drift (GPU getting warmer)
#   only for this experiment: at the end the files are removed, so the next make rebuilds the normal programs
CUDA_VARIANTS   = base B D BD base
VARIANT_SECONDS = 10

cuda_variants:
	for v in $(CUDA_VARIANTS); do \
	  case $$v in \
	    base) f="-DCUDA_OPT_B=0 -DCUDA_OPT_D=0" ;; B) f="-DCUDA_OPT_D=0" ;; D) f="-DCUDA_OPT_B=0" ;; BD) f="" ;; \
	    *) echo "unknown variant $$v"; exit 1 ;; \
	  esac; \
	  rm -f search_cuda_kernel.cubin cuda_tune search_tests; \
	  $(MAKE) -s search_tests cuda_tune CUDA_VFLAGS="$$f" > /dev/null || exit 1; \
	  ./search_tests > /dev/null 2>&1 && t=ok || t=FAILED; \
	  printf "%-5s tests %-6s " $$v $$t; ./cuda_tune $(BENCH_FILE) $(VARIANT_SECONDS) - quick | grep -v initialize_cuda || exit 1; \
	done; rm -f search_cuda_kernel.cubin cuda_tune search_tests

# registers / local memory (spills) used by the kernels: make cuda_resources
cuda_resources:	aad_search_cuda_kernel.cu
	nvcc -arch=$(CUDA_ARCH) --resource-usage -I$(CUDA_DIR)/include --cubin $< -o /dev/null


#
# WebAssembly version (group 2): make wasm  (needs Emscripten in the PATH: source ~/emsdk/emsdk_env.sh)
#
#   wasm/build/aad_wasm_simd.js + .wasm    with WebAssembly SIMD (engines scalar, wasm_simd, wasm_simd8)
#   wasm/build/aad_wasm.js + .wasm         without SIMD, for browsers that lack it (engine scalar)
#   make wasm_serve    serves this folder on port 8000: open http://localhost:8000/wasm/ (or http://<this PC's IP>:8000/wasm/
#                      from a phone on the same network)
#   make wasm_test     search_tests compiled to WebAssembly and run with node (same checks; sha1sum / gzip -t skipped)
#

EMCC            ?= emcc
WASM_CFLAGS      = -O3 -Wall -Wextra -Wshadow -Werror -I.
WASM_EXPORTS     = _aad_prepare,_aad_n_engines,_aad_engine_name,_aad_engine_batch,_aad_search,_aad_hit,_aad_save,_aad_job_info
WASM_LDFLAGS     = -sMODULARIZE=1 -sEXPORT_NAME=createAadModule -sENVIRONMENT=web,worker,node -sALLOW_MEMORY_GROWTH=1 \
                   -sFORCE_FILESYSTEM=1 -sEXPORTED_RUNTIME_METHODS=FS,ccall,cwrap,UTF8ToString -sEXPORTED_FUNCTIONS=$(WASM_EXPORTS)
WASM_SOURCES     = wasm/aad_wasm.c $(SEARCH_HEADERS)

wasm:	wasm/build/aad_wasm_simd.js wasm/build/aad_wasm.js

wasm/build/aad_wasm_simd.js:	$(WASM_SOURCES)
	mkdir -p wasm/build
	$(EMCC) $(WASM_CFLAGS) -msimd128 $< -o $@ $(WASM_LDFLAGS)

wasm/build/aad_wasm.js:	$(WASM_SOURCES)
	mkdir -p wasm/build
	$(EMCC) $(WASM_CFLAGS) $< -o $@ $(WASM_LDFLAGS)

wasm_serve:	wasm
	python3 -m http.server 8000

wasm_test:	search_tests.c $(SEARCH_HEADERS)
	mkdir -p wasm/build
	$(EMCC) $(WASM_CFLAGS) -msimd128 $< -o wasm/build/search_tests.js -sNODERAWFS=1 -sENVIRONMENT=node -sALLOW_MEMORY_GROWTH=1
	node wasm/build/search_tests.js


#
# clean up
#

clean:
	rm -f sha1_cpu_tests
	rm -f sha1_cuda_test sha1_cuda_kernel.cubin
	rm -f parse_png
	rm -f a.out
	rm -f sha1_search search_tests sha1_file test_midstate test_nonce sha1_server sha1_client sha1_mpi
	rm -f cuda_step1 cuda_step2 cuda_tune search_cuda_kernel.cubin
	rm -f aad_engine_metal.o


#
# test the SHA1_UPDATE macro
#

sha1_cpu_tests:	aad_sha1_cpu_tests.c aad_sha1.h aad_data_types.h aad_utilities.h makefile
	cc -march=native -Wall -Wextra -Wshadow -Werror -O3 $< -o $@

sha1_cuda_test:	aad_sha1_cuda_test.c sha1_cuda_kernel.cubin aad_sha1.h aad_data_types.h aad_utilities.h aad_cuda_utilities.h makefile
	cc -march=native -Wall -Wextra -Wshadow -Werror -O3 -I$(CUDA_DIR)/include $< -o $@ -lcuda


#
# compile the CUDA kernels
#

sha1_cuda_kernel.cubin:	aad_sha1_cuda_kernel.cu aad_sha1.h makefile
	nvcc -arch=$(CUDA_ARCH) --compiler-options -O2,-Wall,-Wextra -I$(CUDA_DIR)/include --cubin $< -o $@


#
# show the structure of PNG files
#
parse_png:	parse_png.c aad_png_crc.h
	cc -march=native -Wall -Wextra -Wshadow -Werror -O3 $< -o $@
