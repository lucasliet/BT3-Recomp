#ifndef PS2X_PS5_THREAD_EXIT_H
#define PS2X_PS5_THREAD_EXIT_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Runs the calling thread's thread_local destructors. Called when a thread's start routine returns.
 */
void ps5_thread_local_destructors_run(void);

#ifdef __cplusplus
}
#endif

#endif
