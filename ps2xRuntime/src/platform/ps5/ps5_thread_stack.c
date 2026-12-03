/*
 * Minimum thread stack for the PS5 title. std::thread cannot choose a stack size and the title's
 * default is small enough that a worker overflowed it in BattleShip-Remix (SIGILL, then SIGSEGV on
 * the guard page). The link wraps pthread_create (PS5_EXTRA_WRAPS in cmake/ps5/PS5Runtime.cmake,
 * applied by scripts/ps5/native-app-stage.sh) so every thread gets at least kMinimumStackSize.
 * Adapted from BattleShip-Remix port/ps5/ps5_thread_stack.c (MIT).
 */
#ifdef __PS5__

#include <errno.h>
#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

#include "ps5_thread_exit.h"

int __real_pthread_create(pthread_t *thread, const pthread_attr_t *attributes, void *(*start)(void *),
                          void *argument);

/* 2 MiB, BattleShip-Remix's figure. The Linux default the game is validated with is 8 MiB, but with
 * that minimum the console refused every guest thread (pthread_create: EAGAIN) on the first boot. */
static const size_t kMinimumStackSize = 2u * 1024u * 1024u;
/* Tried when the console refuses kMinimumStackSize: stacks come out of the flexible-memory budget. */
static const size_t kFallbackStackSize = 512u * 1024u;

struct ps5_thread_start {
    void *(*start)(void *);
    void *argument;
};

/**
 * Thread entry: runs the caller's start routine, then the thread_local destructors while the
 * thread's TLS block is still alive (see ps5_thread_exit.c).
 * @param opaque the heap-allocated ps5_thread_start, owned by this call
 * @return what the start routine returned
 */
static void *run_thread_start(void *opaque) {
    struct ps5_thread_start thread_start = *(struct ps5_thread_start *)opaque;
    free(opaque);
    void *result = thread_start.start(thread_start.argument);
    ps5_thread_local_destructors_run();
    return result;
}

/**
 * Creates a thread with the caller's attributes, raising the stack to kMinimumStackSize when the
 * attributes ask for less (or for the default), and entering through run_thread_start.
 * @return the pthread_create result (EAGAIN when the entry record cannot be allocated)
 */
int __wrap_pthread_create(pthread_t *thread, const pthread_attr_t *attributes, void *(*start)(void *),
                          void *argument) {
    pthread_attr_t sized;
    if (attributes != NULL) {
        sized = *attributes;
    } else if (pthread_attr_init(&sized) != 0) {
        return __real_pthread_create(thread, attributes, start, argument);
    }
    size_t stack_size = 0;
    if (pthread_attr_getstacksize(&sized, &stack_size) != 0 || stack_size < kMinimumStackSize) {
        pthread_attr_setstacksize(&sized, kMinimumStackSize);
    }
    struct ps5_thread_start *thread_start = malloc(sizeof(*thread_start));
    if (thread_start == NULL) {
        if (attributes == NULL) {
            pthread_attr_destroy(&sized);
        }
        return EAGAIN;
    }
    thread_start->start = start;
    thread_start->argument = argument;
    int result = __real_pthread_create(thread, &sized, run_thread_start, thread_start);
    if (result == EAGAIN && pthread_attr_setstacksize(&sized, kFallbackStackSize) == 0) {
        fprintf(stderr, "[ps5] pthread_create: EAGAIN with a %zu-byte stack, retrying with %zu\n",
                (size_t)kMinimumStackSize, (size_t)kFallbackStackSize);
        result = __real_pthread_create(thread, &sized, run_thread_start, thread_start);
    }
    if (result != 0) {
        free(thread_start);
    }
    if (attributes == NULL) {
        pthread_attr_destroy(&sized);
    }
    return result;
}

#endif
