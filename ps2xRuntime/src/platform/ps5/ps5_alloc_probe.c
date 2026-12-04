/*
 * One-shot measure of what a small malloc/free pair and an uncontended mutex cost on the console. The frame's census and
 * epilogue, which are hash-map and vector work, ran 20x and 150x slower than on Linux on
 * 2026-12-04 with the clock already ruled out; the allocator and the locks are the next shared
 * suspects (the guest schedulers take a mutex per wait and per wake).
 */
#ifdef __PS5__

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

/**
 * Times a batch of malloc/free pairs of `size` bytes, keeping `live` blocks alive in a ring.
 * @param size bytes per block
 * @return nanoseconds per malloc/free pair
 */
static double ps5_alloc_pair_ns(size_t size) {
    enum { kPairs = 20000, kLive = 64 };
    void *ring[kLive] = {0};
    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);
    for (int i = 0; i < kPairs; ++i) {
        free(ring[i % kLive]);
        ring[i % kLive] = malloc(size);
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    for (int i = 0; i < kLive; ++i) {
        free(ring[i]);
    }
    return ((double)(end.tv_sec - start.tv_sec) * 1e9 + (double)(end.tv_nsec - start.tv_nsec)) / kPairs;
}

/**
 * Times a batch of uncontended pthread_mutex_lock/unlock pairs.
 * @return nanoseconds per lock/unlock pair
 */
static double ps5_mutex_pair_ns(void) {
    enum { kPairs = 20000 };
    pthread_mutex_t mutex;
    pthread_mutex_init(&mutex, NULL);
    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);
    for (int i = 0; i < kPairs; ++i) {
        pthread_mutex_lock(&mutex);
        pthread_mutex_unlock(&mutex);
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    pthread_mutex_destroy(&mutex);
    return ((double)(end.tv_sec - start.tv_sec) * 1e9 + (double)(end.tv_nsec - start.tv_nsec)) / kPairs;
}

/** Logs the cost of malloc/free pairs at a few block sizes and of an uncontended mutex. */
void ps5_log_alloc_cost(void) {
    fprintf(stderr, "[ps5-mutex] lock+unlock uncontended: %.1f ns\n", ps5_mutex_pair_ns());
    fprintf(stderr, "[ps5-alloc] malloc+free: 32 B %.1f ns, 256 B %.1f ns, 4 KiB %.1f ns, 64 KiB %.1f ns\n",
            ps5_alloc_pair_ns(32), ps5_alloc_pair_ns(256), ps5_alloc_pair_ns(4096), ps5_alloc_pair_ns(65536));
}

#endif
