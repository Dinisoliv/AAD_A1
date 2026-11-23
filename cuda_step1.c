//
// AAD_A1 --- CUDA engine, step 1 test: GPU hashes for N counters must equal the CPU hashes
//
// usage: ./cuda_step1 [FILE]   (default examples/example_frame_001.ppm)
//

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
#include "aad_cuda_utilities.h"

#define N_THREADS (1u << 16)

int main(int argc,char **argv)
{
  const char *file_name = (argc > 1) ? argv[1] : "examples/example_frame_001.ppm";
  static search_job_t job;
  file_buf_t f;
  cuda_data_t cd;
  CUdeviceptr d_job,d_crc;
  size_t size;
  u64_t first = 1234567u;
  int bad = 0;

  (void)host_to_device_copy; // helper of aad_cuda_utilities.h not used here (silences -Werror=unused-function)
  // 1. the job, exactly as for the scalar engine
  if(prepare_file(file_name,32,&f,&job) != 0)
    return 1;
  // 2. CUDA: load the cubin and the kernel, allocate the output (5 words per thread)
  memset(&cd,0,sizeof(cd));
  cd.device_number = 0;
  cd.cubin_file_name = "search_cuda_kernel.cubin";
  cd.kernel_name = "search_cuda_step1_kernel";
  cd.data_size[0] = N_THREADS * 5u * (u32_t)sizeof(u32_t);
  cd.data_size[1] = 0u;
  initialize_cuda(&cd);
  // 3. copy the job and the CRC table into the __constant__ variables (size check: same struct layout on both sides)
  CU_CALL( cuModuleGetGlobal , (&d_job,&size,cd.cu_module,"c_job") );
  if(size != sizeof(job))
  {
    fprintf(stderr,"c_job has %zu bytes on the GPU but search_job_t has %zu on the CPU\n",size,sizeof(job));
    return 1;
  }
  CU_CALL( cuMemcpyHtoD , (d_job,&job,sizeof(job)) );
  CU_CALL( cuModuleGetGlobal , (&d_crc,&size,cd.cu_module,"c_crc_table") );
  CU_CALL( cuMemcpyHtoD , (d_crc,png_crc_table,sizeof(png_crc_table)) );
  // 4. launch: one thread per counter
  cd.grid_dim_x = N_THREADS / (u32_t)RECOMENDED_CUDA_BLOCK_SIZE;
  cd.block_dim_x = (u32_t)RECOMENDED_CUDA_BLOCK_SIZE;
  cd.n_kernel_arguments = 2;
  cd.arg[0] = &first;
  cd.arg[1] = &cd.device_data[0];
  launch_kernel(&cd);
  device_to_host_copy(&cd,0);
  // 5. compare with the CPU
  u32_t *gpu = (u32_t *)cd.host_data[0];
  for(u32_t n = 0;n < N_THREADS;n++)
  {
    u32_t tail[MAX_TAIL_CHUNKS * 16],hash[5];
    memcpy(tail,job.tail,sizeof(tail));
    write_nonce(&job,tail,first + n);
    job_hash(&job,tail,hash);
    if(memcmp(hash,&gpu[5u * n],sizeof(hash)) != 0 && bad++ < 5)
      fprintf(stderr,"counter %llu: cpu %08x... gpu %08x...\n",(unsigned long long)(first + n),hash[0],gpu[5u * n]);
  }
  printf("%s: %u counters, %d mismatches -> %s\n",file_name,N_THREADS,bad,(bad == 0) ? "PASSED" : "FAILED");
  terminate_cuda(&cd);
  free(f.data);
  return bad != 0;
}
