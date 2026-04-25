#include <cuda.h>
#include "../cudaDMA_include/cudaDMA.h"

#define NUM_ITERS 2048
#define COMPUTE_THREADS_PER_CTA 32 * 8
#define CTA_COUNT 14
#define DMA_SZ 4 * COMPUTE_THREADS_PER_CTA
#define DMA_THREADS_PER_LD 32 * 1

__global__ void saxpy_baseline (float* y, float* x, float a, clock_t * timer_vals) 
{
  for (int i=0; i < NUM_ITERS; i++) {
    unsigned int idx = i * COMPUTE_THREADS_PER_CTA * CTA_COUNT + blockIdx.x * COMPUTE_THREADS_PER_CTA + threadIdx.x;
    y[idx] = a * x[idx] + y[idx];
  }
}