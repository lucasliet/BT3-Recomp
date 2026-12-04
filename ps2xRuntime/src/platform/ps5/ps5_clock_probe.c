/*
 * One-shot measure of what a monotonic clock read costs on the console. The replay loop and the
 * schedulers read the clock per command and per wait; on Linux that is a ~20 ns vDSO call, and a
 * fight ran ~8x slower per command on the PS5 with nothing else to explain it (2026-12-04).
 */
#ifdef __PS5__

#include <stdio.h>
#include <time.h>

/**
 * Returns the nanoseconds between two timespecs.
 * @param from earlier reading
 * @param to later reading
 * @return to - from, in nanoseconds
 */
static long long ps5_timespec_ns(const struct timespec *from, const struct timespec *to) {
    return (long long)(to->tv_sec - from->tv_sec) * 1000000000LL + (to->tv_nsec - from->tv_nsec);
}

/**
 * Times a batch of clock_gettime(CLOCK_MONOTONIC) calls and logs the cost of one call.
 */
void ps5_log_clock_cost(void) {
    enum { kCalls = 20000 };
    struct timespec start, end, scratch;
    clock_gettime(CLOCK_MONOTONIC, &start);
    for (int i = 0; i < kCalls; ++i) {
        clock_gettime(CLOCK_MONOTONIC, &scratch);
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    fprintf(stderr, "[ps5-clock] clock_gettime(CLOCK_MONOTONIC): %.1f ns per call (%d calls)\n",
            (double)ps5_timespec_ns(&start, &end) / kCalls, kCalls);
}

#endif
