#ifndef PS2X_PS5_GPU_STAT_H
#define PS2X_PS5_GPU_STAT_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Called at the entry of every replay call on the render thread. With PS2X_GPUSTAT=1 it marks that
 * thread, so its calls into the GL driver's kernel interface are timed, and once per second it
 * prints the [gpustat] line to stderr.
 */
void ps5_gpu_stat_enter(void);

#ifdef __cplusplus
}
#endif

#endif
