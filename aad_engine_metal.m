//
// AAD_A1 --- Metal engine (Group 1, "other framework"): the host side of aad_search_metal_kernel.metal
//
//   first call:  find the GPU, read aad_data_types.h + aad_sha1.h + aad_search_metal_kernel.metal from the current folder
//                and compile them as one text (MTA, MTC), check the job layout (MTB), create the buffers
//   every call:  copy the job if it changed, then launches of at most METAL_MAX_LAUNCH counters; each launch: reset the
//                hit counter, run the kernel, wait, collect the hits
//   kernels:     metal_fast_kernel for 1 tail chunk without CRC (MFA, MFB), metal_search_kernel for everything else;
//                METAL_FAST=0 in the environment forces metal_search_kernel (MFC: A/B timing)
//   result:      the hits in increasing order, like the CPU engines; the return value counts all of them
//
// Apple GPUs share memory with the CPU (unified memory), so the buffers are "shared": no copies to and from the GPU
//
// build: clang -fobjc-arc -c aad_engine_metal.m (make METAL=1), link with -framework Metal -framework Foundation
//

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include "aad_data_types.h"
#include "aad_search.h"
#include "aad_engine_metal.h"

typedef struct // same as metal_params_t in the kernel source (checked by the layout check)
{
  u64_t first;
  u64_t count;
  u32_t per_thread;
}
metal_params_t;

static id<MTLDevice> metal_device;
static id<MTLCommandQueue> metal_queue;
static id<MTLComputePipelineState> metal_search,metal_fast;
static id<MTLBuffer> metal_job_buf,metal_crc_buf,metal_params_buf,metal_n_hits_buf,metal_hits_buf;
static search_job_t metal_job_copy; // the job that is in metal_job_buf (copied again only when it changes)
static int metal_ready = 0,metal_have_job = 0,metal_use_fast = 1;

static void metal_fail(const char *what,NSError *err)
{
  fprintf(stderr,"metal engine: %s%s%s\n",what,(err != nil) ? ": " : "",(err != nil) ? [[err localizedDescription] UTF8String] : "");
  exit(1);
}

static NSString *metal_read(const char *file_name)
{
  NSError *err = nil;
  NSString *text = [NSString stringWithContentsOfFile:@(file_name) encoding:NSUTF8StringEncoding error:&err];
  if(text == nil)
    metal_fail("cannot read a kernel source file (run from the AAD_A1 folder)",err);
  return text;
}

// MTB: the struct layout seen by Metal must be exactly the C one
static void metal_check_layout(id<MTLLibrary> lib)
{
  const u32_t expected[18] =
  {
    (u32_t)sizeof(search_job_t),
    (u32_t)offsetof(search_job_t,tail),(u32_t)offsetof(search_job_t,n_tail_chunks),(u32_t)offsetof(search_job_t,tail_file_offset),
    (u32_t)offsetof(search_job_t,tail_file_size),(u32_t)offsetof(search_job_t,nonce_pos),(u32_t)offsetof(search_job_t,nonce_len),
    (u32_t)offsetof(search_job_t,radix),(u32_t)offsetof(search_job_t,nonce_base),(u32_t)offsetof(search_job_t,zero_bits),
    (u32_t)offsetof(search_job_t,crc_pos),(u32_t)offsetof(search_job_t,crc_from),(u32_t)offsetof(search_job_t,crc_init),
    (u32_t)offsetof(search_job_t,crc_fast),(u32_t)offsetof(search_job_t,crc_const),(u32_t)offsetof(search_job_t,crc_digit),
    (u32_t)sizeof(metal_params_t),(u32_t)offsetof(metal_params_t,per_thread)
  };
  NSError *err = nil;
  id<MTLFunction> fn = [lib newFunctionWithName:@"metal_layout_kernel"];
  id<MTLComputePipelineState> ps = (fn != nil) ? [metal_device newComputePipelineStateWithFunction:fn error:&err] : nil;
  if(ps == nil)
    metal_fail("cannot create the layout check kernel",err);
  id<MTLBuffer> out = [metal_device newBufferWithLength:sizeof(expected) options:MTLResourceStorageModeShared];
  id<MTLCommandBuffer> cb = [metal_queue commandBuffer];
  id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
  [enc setComputePipelineState:ps];
  [enc setBuffer:out offset:0 atIndex:0];
  [enc dispatchThreads:MTLSizeMake(1,1,1) threadsPerThreadgroup:MTLSizeMake(1,1,1)];
  [enc endEncoding];
  [cb commit];
  [cb waitUntilCompleted];
  const u32_t *got = (const u32_t *)[out contents];
  for(int i = 0;i < 18;i++)
    if(got[i] != expected[i])
    {
      fprintf(stderr,"metal engine: job layout differs from C at check %d (Metal %u, C %u): "
                     "update aad_search_metal_kernel.metal to match aad_search.h\n",i,got[i],expected[i]);
      exit(1);
    }
}

static void metal_init(void)
{
  NSError *err = nil;

  if((metal_device = MTLCreateSystemDefaultDevice()) == nil)
    metal_fail("no Metal GPU",nil);
  metal_queue = [metal_device newCommandQueue];
  // MTC: one text, because the run-time compiler cannot #include our files
  NSString *source = [NSString stringWithFormat:@"%@\n%@\n%@",metal_read("aad_data_types.h"),metal_read("aad_sha1.h"),
                                                metal_read("aad_search_metal_kernel.metal")];
  id<MTLLibrary> lib = [metal_device newLibraryWithSource:source options:[MTLCompileOptions new] error:&err];
  if(lib == nil)
    metal_fail("the kernel source does not compile",err);
  metal_check_layout(lib);
  id<MTLFunction> fn = [lib newFunctionWithName:@"metal_search_kernel"];
  metal_search = (fn != nil) ? [metal_device newComputePipelineStateWithFunction:fn error:&err] : nil;
  if(metal_search == nil)
    metal_fail("cannot create the search kernel",err);
  fn = [lib newFunctionWithName:@"metal_fast_kernel"];
  metal_fast = (fn != nil) ? [metal_device newComputePipelineStateWithFunction:fn error:&err] : nil;
  if(metal_fast == nil)
    metal_fail("cannot create the fast search kernel",err);
  const char *fast = getenv("METAL_FAST");
  metal_use_fast = (fast == NULL || strcmp(fast,"0") != 0);
  metal_job_buf = [metal_device newBufferWithLength:sizeof(search_job_t) options:MTLResourceStorageModeShared];
  metal_crc_buf = [metal_device newBufferWithBytes:png_crc_table length:sizeof(png_crc_table) options:MTLResourceStorageModeShared];
  metal_params_buf = [metal_device newBufferWithLength:sizeof(metal_params_t) options:MTLResourceStorageModeShared];
  metal_n_hits_buf = [metal_device newBufferWithLength:sizeof(u32_t) options:MTLResourceStorageModeShared];
  metal_hits_buf = [metal_device newBufferWithLength:METAL_MAX_HITS * sizeof(u64_t) options:MTLResourceStorageModeShared];
  metal_ready = 1;
}

static int metal_compare_u64(const void *a,const void *b)
{
  u64_t x = *(const u64_t *)a,y = *(const u64_t *)b;
  return (x > y) - (x < y);
}

int search_metal(const search_job_t *job,u64_t first,u64_t count,u64_t *hits,int max_hits)
{
  int total = 0,stored = 0;

  if(!metal_ready)
    metal_init();
  if(!metal_have_job || memcmp(&metal_job_copy,job,sizeof(search_job_t)) != 0)
  {
    memcpy([metal_job_buf contents],job,sizeof(search_job_t));
    memcpy(&metal_job_copy,job,sizeof(search_job_t));
    metal_have_job = 1;
  }
  id<MTLComputePipelineState> kernel = (metal_use_fast && job->n_tail_chunks == 1 && job->crc_pos < 0) ? metal_fast : metal_search;
  NSUInteger group = [kernel maxTotalThreadsPerThreadgroup];
  if(group > METAL_GROUP)
    group = METAL_GROUP;
  for(u64_t done = 0;done < count;)
  {
    u64_t piece = (count - done < METAL_MAX_LAUNCH) ? count - done : METAL_MAX_LAUNCH;
    metal_params_t *p = (metal_params_t *)[metal_params_buf contents];
    p->first = first + done;
    p->count = piece;
    p->per_thread = METAL_PER_THREAD;
    *(u32_t *)[metal_n_hits_buf contents] = 0u;
    @autoreleasepool
    {
      id<MTLCommandBuffer> cb = [metal_queue commandBuffer];
      id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
      [enc setComputePipelineState:kernel];
      [enc setBuffer:metal_job_buf offset:0 atIndex:0];
      [enc setBuffer:metal_crc_buf offset:0 atIndex:1];
      [enc setBuffer:metal_params_buf offset:0 atIndex:2];
      [enc setBuffer:metal_n_hits_buf offset:0 atIndex:3];
      [enc setBuffer:metal_hits_buf offset:0 atIndex:4];
      [enc dispatchThreads:MTLSizeMake((NSUInteger)((piece + METAL_PER_THREAD - 1u) / METAL_PER_THREAD),1,1)
            threadsPerThreadgroup:MTLSizeMake(group,1,1)];
      [enc endEncoding];
      [cb commit];
      [cb waitUntilCompleted];
      if([cb status] != MTLCommandBufferStatusCompleted)
        metal_fail("a GPU launch failed",[cb error]);
    }
    u32_t n = *(const u32_t *)[metal_n_hits_buf contents];
    const u64_t *h = (const u64_t *)[metal_hits_buf contents];
    for(u32_t i = 0;i < n && i < METAL_MAX_HITS;i++)
      if(stored < max_hits)
        hits[stored++] = h[i];
    total += (int)n;
    done += piece;
  }
  qsort(hits,(size_t)stored,sizeof(u64_t),metal_compare_u64);
  return total;
}
