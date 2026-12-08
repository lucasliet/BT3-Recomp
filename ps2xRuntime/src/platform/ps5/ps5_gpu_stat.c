/*
 * [gpustat] PS2X_GPUSTAT=1: what the render thread's CPU time is made of on the console, one line
 * per second. The GL driver submits every batch of draws through sceAgcDriverSubmitDcb, ends the
 * submit period with sceAgcSuspendPoint, and waits for the GPU in a spin that turns into
 * sceKernelUsleep after 200 us. The link wraps those names (PS5_EXTRA_WRAPS), so a thread marked by
 * ps5_gpu_stat_enter() counts every call with its wall and CPU time; the user and system CPU of the
 * thread come from getrusage. A thread CPU share near 100% of the wall time says the thread runs,
 * not what it runs: these counters say whether it is the kernel, a wait or the driver's own code.
 */
#ifdef __PS5__

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>

#include "ps5_gpu_stat.h"

int __real_sceAgcDriverSubmitDcb(void *commands);
int __real_sceAgcSuspendPoint(void);
int __real_sceKernelUsleep(unsigned int microseconds);
int __real_usleep(unsigned int microseconds);

typedef struct {
    uint64_t calls;
    uint64_t wallNs;
    uint64_t cpuNs;
} Ps5GpuStatBucket;

static int g_on;
static int g_usageOn;
static _Thread_local int t_render;
static _Thread_local Ps5GpuStatBucket t_submit, t_suspend, t_sleep;
static struct rusage g_lastUsage;
static uint64_t g_lastReportNs;

/** @return nanoseconds of the monotonic clock */
static uint64_t ps5_gpu_stat_wall_ns(void) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (uint64_t)now.tv_sec * 1000000000u + (uint64_t)now.tv_nsec;
}

/** @return nanoseconds of CPU time the calling thread has used */
static uint64_t ps5_gpu_stat_cpu_ns(void) {
    struct timespec now;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &now);
    return (uint64_t)now.tv_sec * 1000000000u + (uint64_t)now.tv_nsec;
}

/** @return nonzero when PS2X_GPUSTAT asks for the statistics */
static int ps5_gpu_stat_requested(void) {
    const char *value = getenv("PS2X_GPUSTAT");
    return value && value[0] && value[0] != '0';
}

/** @return nonzero when the console resolves the getrusage import: an import it lacks stays null, and a call crashes */
static int ps5_gpu_stat_has_getrusage(void) {
    const void *address;
    __asm__("" : "=r"(address) : "0"((const void *)&getrusage));
    return address != NULL;
}

static int ps5_gpu_stat_call_submit(void *argument) {
    return __real_sceAgcDriverSubmitDcb(argument);
}

static int ps5_gpu_stat_call_suspend(void *argument) {
    (void)argument;
    return __real_sceAgcSuspendPoint();
}

static int ps5_gpu_stat_call_kernel_usleep(void *argument) {
    return __real_sceKernelUsleep((unsigned)(uintptr_t)argument);
}

static int ps5_gpu_stat_call_usleep(void *argument) {
    return __real_usleep((unsigned)(uintptr_t)argument);
}

/**
 * Runs one driver call on the render thread's account.
 * @param bucket receives the call and the wall and CPU time it took
 * @param call the driver call
 * @param argument the call's argument
 * @return the call's result
 */
static int ps5_gpu_stat_timed(Ps5GpuStatBucket *bucket, int (*call)(void *), void *argument) {
    const uint64_t wall0 = ps5_gpu_stat_wall_ns(), cpu0 = ps5_gpu_stat_cpu_ns();
    const int result = call(argument);
    ++bucket->calls;
    bucket->wallNs += ps5_gpu_stat_wall_ns() - wall0;
    bucket->cpuNs += ps5_gpu_stat_cpu_ns() - cpu0;
    return result;
}

int __wrap_sceAgcDriverSubmitDcb(void *commands) {
    if (!t_render) return __real_sceAgcDriverSubmitDcb(commands);
    return ps5_gpu_stat_timed(&t_submit, ps5_gpu_stat_call_submit, commands);
}

int __wrap_sceAgcSuspendPoint(void) {
    if (!t_render) return __real_sceAgcSuspendPoint();
    return ps5_gpu_stat_timed(&t_suspend, ps5_gpu_stat_call_suspend, NULL);
}

int __wrap_sceKernelUsleep(unsigned int microseconds) {
    if (!t_render) return __real_sceKernelUsleep(microseconds);
    return ps5_gpu_stat_timed(&t_sleep, ps5_gpu_stat_call_kernel_usleep, (void *)(uintptr_t)microseconds);
}

int __wrap_usleep(unsigned int microseconds) {
    if (!t_render) return __real_usleep(microseconds);
    return ps5_gpu_stat_timed(&t_sleep, ps5_gpu_stat_call_usleep, (void *)(uintptr_t)microseconds);
}

/** @return a time value in milliseconds */
static double ps5_gpu_stat_ms(struct timeval value) {
    return (double)value.tv_sec * 1000.0 + (double)value.tv_usec / 1000.0;
}

/**
 * Prints the line of the period since the previous one and empties the buckets.
 * @param now nanoseconds of the monotonic clock at the end of the period
 */
static void ps5_gpu_stat_report(uint64_t now) {
    double userMs = 0.0, sysMs = 0.0;
    struct rusage usage;
    if (g_usageOn && getrusage(RUSAGE_THREAD, &usage) == 0) {
        userMs = ps5_gpu_stat_ms(usage.ru_utime) - ps5_gpu_stat_ms(g_lastUsage.ru_utime);
        sysMs = ps5_gpu_stat_ms(usage.ru_stime) - ps5_gpu_stat_ms(g_lastUsage.ru_stime);
        g_lastUsage = usage;
    }
    const uint64_t periodNs = now - g_lastReportNs;
    g_lastReportNs = now;
    const double perSecond = periodNs ? 1.0e9 / (double)periodNs : 1.0;
    fprintf(stderr, "[gpustat] thread cpu user %.0f ms/s sys %.0f ms/s | dcb submit %lu calls %.0f ms/s (cpu %.0f ms/s)"
                    " | suspend %lu calls %.0f ms/s | usleep %lu calls %.0f ms/s\n",
            userMs * perSecond, sysMs * perSecond, (unsigned long)t_submit.calls,
            (double)t_submit.wallNs / 1.0e6 * perSecond, (double)t_submit.cpuNs / 1.0e6 * perSecond,
            (unsigned long)t_suspend.calls, (double)t_suspend.wallNs / 1.0e6 * perSecond,
            (unsigned long)t_sleep.calls, (double)t_sleep.wallNs / 1.0e6 * perSecond);
    memset(&t_submit, 0, sizeof t_submit);
    memset(&t_suspend, 0, sizeof t_suspend);
    memset(&t_sleep, 0, sizeof t_sleep);
}

void ps5_gpu_stat_enter(void) {
    if (!g_on) {
        if (!ps5_gpu_stat_requested()) return;
        g_on = 1;
        g_usageOn = ps5_gpu_stat_has_getrusage() && getrusage(RUSAGE_THREAD, &g_lastUsage) == 0;
        g_lastReportNs = ps5_gpu_stat_wall_ns();
        /* The addresses relate the sampler's counters to these entry points: the console's libraries have no symbols here. */
        fprintf(stderr, "[gpustat-fn] sceKernelUsleep=%p usleep=%p sceAgcDriverSubmitDcb=%p sceAgcSuspendPoint=%p\n",
                (void *)__real_sceKernelUsleep, (void *)__real_usleep, (void *)__real_sceAgcDriverSubmitDcb,
                (void *)__real_sceAgcSuspendPoint);
    }
    t_render = 1;
    const uint64_t now = ps5_gpu_stat_wall_ns();
    if (now - g_lastReportNs >= 1000000000u) ps5_gpu_stat_report(now);
}

#endif
