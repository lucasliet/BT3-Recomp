/*
 * Minimum thread stack for the PS5 title. std::thread cannot choose a stack size and the title's
 * default is small enough that a worker overflowed it in BattleShip-Remix (SIGILL, then SIGSEGV on
 * the guard page). The link wraps pthread_create (PS5_EXTRA_WRAPS in cmake/ps5/PS5Runtime.cmake,
 * applied by scripts/ps5/native-app-stage.sh) so every thread gets at least kMinimumStackSize.
 * Adapted from BattleShip-Remix port/ps5/ps5_thread_stack.c (MIT).
 */
#ifdef __PS5__

#include <pthread.h>
#include <stddef.h>

int __real_pthread_create(pthread_t *thread, const pthread_attr_t *attributes, void *(*start)(void *),
                          void *argument);

/* 2 MiB, BattleShip-Remix's figure. The Linux default the game is validated with is 8 MiB, but with
 * that minimum the console refused every guest thread (pthread_create: EAGAIN) on the first boot. */
static const size_t kMinimumStackSize = 2u * 1024u * 1024u;

/**
 * Creates a thread with the caller's attributes, raising the stack to kMinimumStackSize when the
 * attributes ask for less (or for the default).
 * @return the pthread_create result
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
    int result = __real_pthread_create(thread, &sized, start, argument);
    if (attributes == NULL) {
        pthread_attr_destroy(&sized);
    }
    return result;
}

#endif
