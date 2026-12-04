/*
 * clock_gettime for the monotonic and realtime clocks from the CPU's time-stamp counter. On the
 * console each call is a kernel round trip of ~876 ns (measured 2026-12-04, against ~20 ns for the
 * vDSO on Linux), and the replay loop, the guest schedulers and std::chrono read the clock thousands
 * of times a frame. The TSC is invariant and shared by every core, and the GL driver already times
 * itself with rdtsc. Each clock is anchored once to a real reading, so absolute values stay right;
 * every other clock id goes to the kernel. The link wraps the name (PS5_EXTRA_WRAPS).
 */
#ifdef __PS5__

#include <pthread.h>
#include <stdint.h>
#include <time.h>

int __real_clock_gettime(clockid_t clock, struct timespec *out);
uint64_t sceKernelGetTscFrequency(void);

typedef struct {
    uint64_t tsc;
    int64_t ns;
} ps5_clock_anchor;

static pthread_once_t ps5_clock_once = PTHREAD_ONCE_INIT;
static uint64_t ps5_tsc_hz;
static ps5_clock_anchor ps5_monotonic_anchor;
static ps5_clock_anchor ps5_realtime_anchor;

/**
 * Reads the time-stamp counter.
 * @return the current TSC value
 */
static inline uint64_t ps5_read_tsc(void) {
    uint32_t low, high;
    __asm__ volatile("rdtsc" : "=a"(low), "=d"(high));
    return ((uint64_t)high << 32) | low;
}

/**
 * Pairs a TSC value with one real reading of `clock`.
 * @param clock the clock to anchor
 * @param anchor receives the pair
 */
static void ps5_anchor_clock(clockid_t clock, ps5_clock_anchor *anchor) {
    struct timespec now;
    __real_clock_gettime(clock, &now);
    anchor->tsc = ps5_read_tsc();
    anchor->ns = (int64_t)now.tv_sec * 1000000000LL + now.tv_nsec;
}

/** Reads the TSC frequency and anchors both clocks; runs once. */
static void ps5_clock_init(void) {
    ps5_tsc_hz = sceKernelGetTscFrequency();
    ps5_anchor_clock(CLOCK_MONOTONIC, &ps5_monotonic_anchor);
    ps5_anchor_clock(CLOCK_REALTIME, &ps5_realtime_anchor);
}

/**
 * Converts the TSC ticks since an anchor into a timespec.
 * @param anchor the clock's anchor
 * @param out receives the time
 */
static void ps5_time_from_tsc(const ps5_clock_anchor *anchor, struct timespec *out) {
    const uint64_t ticks = ps5_read_tsc() - anchor->tsc;
    const int64_t ns = anchor->ns + (int64_t)((unsigned __int128)ticks * 1000000000u / ps5_tsc_hz);
    out->tv_sec = (time_t)(ns / 1000000000LL);
    out->tv_nsec = (long)(ns % 1000000000LL);
}

int __wrap_clock_gettime(clockid_t clock, struct timespec *out) {
    const int monotonic = clock == CLOCK_MONOTONIC || clock == CLOCK_MONOTONIC_PRECISE || clock == CLOCK_MONOTONIC_FAST;
    const int realtime = clock == CLOCK_REALTIME || clock == CLOCK_REALTIME_PRECISE || clock == CLOCK_REALTIME_FAST;
    if (out == NULL || (!monotonic && !realtime)) {
        return __real_clock_gettime(clock, out);
    }
    pthread_once(&ps5_clock_once, ps5_clock_init);
    if (ps5_tsc_hz == 0) {
        return __real_clock_gettime(clock, out);
    }
    ps5_time_from_tsc(monotonic ? &ps5_monotonic_anchor : &ps5_realtime_anchor, out);
    return 0;
}

#endif
