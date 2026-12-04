/*
 * One-shot measure of what a monotonic clock read costs on the console, through the kernel and
 * through the TSC wrap in ps5_fast_clock.c. A kernel read cost ~876 ns on 2026-12-04, ~40x the vDSO
 * on Linux, and the replay loop and the schedulers read the clock per command and per wait.
 */
#ifdef __PS5__

#include <stdio.h>
#include <time.h>

int __real_clock_gettime(clockid_t clock, struct timespec *out);

typedef int (*ps5_clock_reader)(clockid_t clock, struct timespec *out);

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
 * Times a batch of monotonic reads through `reader`, against the kernel clock.
 * @param reader the clock_gettime implementation to time
 * @return nanoseconds per call
 */
static double ps5_clock_call_ns(ps5_clock_reader reader) {
    enum { kCalls = 20000 };
    struct timespec start, end, scratch;
    __real_clock_gettime(CLOCK_MONOTONIC, &start);
    for (int i = 0; i < kCalls; ++i) {
        reader(CLOCK_MONOTONIC, &scratch);
    }
    __real_clock_gettime(CLOCK_MONOTONIC, &end);
    return (double)ps5_timespec_ns(&start, &end) / kCalls;
}

/** Logs the cost of one monotonic read through the kernel and through the TSC wrap. */
void ps5_log_clock_cost(void) {
    struct timespec kernel, wrapped;
    clock_gettime(CLOCK_MONOTONIC, &wrapped);
    __real_clock_gettime(CLOCK_MONOTONIC, &kernel);
    fprintf(stderr, "[ps5-clock] kernel %.1f ns per call, tsc %.1f ns per call, tsc-kernel skew %lld ns\n",
            ps5_clock_call_ns(__real_clock_gettime), ps5_clock_call_ns(clock_gettime),
            ps5_timespec_ns(&kernel, &wrapped));
}

#endif
