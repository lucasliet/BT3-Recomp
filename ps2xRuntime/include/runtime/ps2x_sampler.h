// [samp] PS2X_SAMP=1: sampling profiler without any external tool (the PS5 has none, and neither has this
// host's default install). A process CPU-time timer raises SIGPROF once per millisecond of CPU used by every
// thread together; the signal reaches the threads that called attach() only, so each table holds the program
// counters its thread was executing, or was woken at. PS2X_SAMP_FILE names the output; one file per table
// ("<file>.<tag>") is rewritten every 2500 samples with "<count> <address>" lines sorted by count, the address
// relative to the image base (resolve it with addr2line on the unstripped binary). Touching "<file>.reset"
// empties the tables and "<file>.dump" makes the next report ignore the sample threshold.
// Outside the PS5 the hottest counters also get a "#code <address> <bytes>" line with the machine code around
// them, for code that lives in other images. On the PS5 the samples taken in the console's kernel libraries are
// left out of the tables; their counters go to "#sys <address> <count>" lines in the first table's file.
#pragma once
#include <algorithm>
#include <atomic>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <pthread.h>
#include <sys/time.h>
#include <ucontext.h>
#include <vector>
#if !defined(__PS5__)
#include <dlfcn.h>
#endif

namespace ps2x_sampler
{
constexpr int kTables = 4;
constexpr int kSlots = 4096;
constexpr uint64_t kDumpEvery = 2500;
#if defined(__PS5__)
// The console maps its kernel libraries as code that cannot be read (a read killed the title on 2026-12-07)
// and they carry no symbols here. A thread the signal wakes from a sleep reports the sleep's call as well: on
// 2026-12-07 81% of the render thread's counters sat on one such call. So they are counted apart.
constexpr uintptr_t kSystemCode = 0x800000000ull;
constexpr int kSystemPcs = 24;
struct SystemPc {
    std::atomic<uintptr_t> pc{0};
    std::atomic<uint32_t> count{0};
};
inline SystemPc g_systemPcs[kSystemPcs];
#else
constexpr int kCodeRows = 16;    // hottest counters whose machine code is written out: code outside this image has no symbols
constexpr int kCodeBefore = 16;   // bytes written before each of those counters
constexpr int kCodeBytes = 24;   // bytes written from there
#endif

struct Slot {
    std::atomic<uintptr_t> pc{0};
    std::atomic<uint32_t> count{0};
};

struct Table {
    Slot slots[kSlots];
    std::atomic<uint64_t> total{0};
    std::atomic<uint64_t> dumped{0};
    std::atomic<uint32_t> lost{0};
};

inline Table g_tables[kTables];
inline std::atomic<uint32_t> g_used{0};
inline std::atomic<bool> g_on{false};
inline std::atomic<uint64_t> g_signals{0};   // every SIGPROF that arrived while armed, on any thread
inline volatile sig_atomic_t g_armed = 0;
inline char g_path[256] = "samp.txt";
inline thread_local uint8_t t_tag = 0;   // 0: this thread is not sampled

/** Tells whether PS2X_SAMP=1 is set. */
inline bool enabled()
{
    static const bool on = [](){ const char *v = std::getenv("PS2X_SAMP"); return v && v[0] == '1'; }();
    return on;
}

#if defined(__PS5__)
/** Counts a sample taken in the console's kernel libraries, for the first kSystemPcs distinct addresses. */
inline void noteSystemPc(uintptr_t pc)
{
    for (SystemPc &entry : g_systemPcs)
    {
        uintptr_t seen = entry.pc.load(std::memory_order_relaxed);
        if (seen == pc || entry.pc.compare_exchange_strong(seen, pc, std::memory_order_relaxed))
        {
            entry.count.fetch_add(1, std::memory_order_relaxed);
            return;
        }
    }
}
#endif

/** SIGPROF handler: records the interrupted thread's program counter in its own table. */
inline void record(int, siginfo_t *, void *context)
{
    if (!g_armed) return;
    g_signals.fetch_add(1, std::memory_order_relaxed);
    const uint8_t tag = t_tag;
    if (!tag)
    {
        // A thread that is not a target never becomes one by inheritance (attach unblocks the signal again),
        // so it is taken out for good: the kernel then delivers every expiry to a target. Not on the PS5: its
        // kernel already favours the render thread and this path has not run there.
#if !defined(__PS5__)
        sigset_t set;
        sigemptyset(&set);
        sigaddset(&set, SIGPROF);
        pthread_sigmask(SIG_BLOCK, &set, nullptr);
#endif
        return;
    }
    Table &table = g_tables[tag - 1];
    table.total.fetch_add(1, std::memory_order_relaxed);
#if defined(__x86_64__)
#if defined(__PS5__)
    // The console's register block sits six words further into the context than the SDK's ucontext_t says
    // (ps5_log.c's crash handler measured it): word 28 is the interrupted program counter.
    const uintptr_t pc = ((const unsigned long *)context)[28];
    if (pc >= kSystemCode) { noteSystemPc(pc); return; }
#else
    const uintptr_t pc = (uintptr_t)((const ucontext_t *)context)->uc_mcontext.gregs[REG_RIP];
#endif
#else
    const uintptr_t pc = (uintptr_t)((const ucontext_t *)context)->uc_mcontext.pc;
#endif
    Slot *slots = table.slots;
    for (uint32_t i = (uint32_t)((pc >> 2) * 2654435761u) & (kSlots - 1), probe = 0; probe < kSlots;
         i = (i + 1) & (kSlots - 1), ++probe)
    {
        uintptr_t seen = slots[i].pc.load(std::memory_order_relaxed);
        if (seen == pc || slots[i].pc.compare_exchange_strong(seen, pc, std::memory_order_relaxed))
        {
            slots[i].count.fetch_add(1, std::memory_order_relaxed);
            return;
        }
    }
    table.lost.fetch_add(1, std::memory_order_relaxed);
}

/**
 * Installs the handler and the timer, and blocks SIGPROF on the calling thread, so that threads created
 * afterwards inherit the block. Call it before any other thread exists. Calling it again does nothing.
 */
inline void init()
{
    if (g_on.exchange(true)) return;
    const char *path = std::getenv("PS2X_SAMP_FILE");
    std::snprintf(g_path, sizeof g_path, "%s", path && path[0] ? path : "samp.txt");
    struct sigaction action;
    std::memset(&action, 0, sizeof action);
    action.sa_sigaction = record;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_SIGINFO | SA_RESTART;
    sigaction(SIGPROF, &action, nullptr);
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGPROF);
    pthread_sigmask(SIG_BLOCK, &set, nullptr);
    struct itimerval timer;
    timer.it_interval.tv_sec = 0; timer.it_interval.tv_usec = 1000;
    timer.it_value.tv_sec = 0; timer.it_value.tv_usec = 1000;
    setitimer(ITIMER_PROF, &timer, nullptr);
    g_armed = 1;
}

/**
 * Makes the calling thread a sampling target. It takes the table `tag`, or the next free one.
 * @param tag table to use, 1 to kTables
 */
inline void attach(uint8_t tag)
{
    if (!g_on.load(std::memory_order_relaxed) || t_tag) return;
    uint8_t taken = 0;
    for (uint8_t t = tag < 1 ? 1 : tag; t <= kTables; ++t)
    {
        const uint32_t bit = 1u << t;
        uint32_t used = g_used.load(std::memory_order_relaxed);
        if (!(used & bit) && g_used.compare_exchange_strong(used, used | bit)) { taken = t; break; }
    }
    if (!taken) return;
    t_tag = taken;
    std::fprintf(stderr, "[samp] attach tag=%u\n", (unsigned)taken);
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGPROF);
    pthread_sigmask(SIG_UNBLOCK, &set, nullptr);
}

/** @return load address of the executable image, to subtract from the recorded program counters */
inline uintptr_t imageBase()
{
#if defined(__PS5__)
    return 0;   // the payload loads the title at address 0
#else
    Dl_info info;
    return dladdr((const void *)&record, &info) ? (uintptr_t)info.dli_fbase : 0;
#endif
}

/** @return nonzero when the marker "<file><suffix>" exists; the marker is removed either way when it does */
inline bool takeMarker(const char *suffix)
{
    char marker[288];
    std::snprintf(marker, sizeof marker, "%s%s", g_path, suffix);
    FILE *file = std::fopen(marker, "r");
    if (!file) return false;
    std::fclose(file);
    std::remove(marker);
    return true;
}

/**
 * Empties every table when the "<file>.reset" marker exists: a run that starts measuring late (the fight
 * begins over a minute after launch) drops everything sampled before.
 * @return nonzero when the tables were emptied
 */
inline bool resetIfRequested()
{
    if (!takeMarker(".reset")) return false;
    g_armed = 0;
    for (Table &table : g_tables)
    {
        for (Slot &slot : table.slots)
        {
            slot.pc.store(0, std::memory_order_relaxed);
            slot.count.store(0, std::memory_order_relaxed);
        }
        table.total.store(0); table.dumped.store(0); table.lost.store(0);
    }
#if defined(__PS5__)
    for (SystemPc &entry : g_systemPcs)
    {
        entry.pc.store(0, std::memory_order_relaxed);
        entry.count.store(0, std::memory_order_relaxed);
    }
#endif
    g_armed = 1;
    return true;
}

/**
 * Rewrites the output of every table that gathered kDumpEvery samples since its last write, or every table
 * when the dump marker existed.
 * @return nonzero when at least one file was written
 */
inline bool dump()
{
    if (resetIfRequested()) return false;
    const bool forced = takeMarker(".dump");   // a run that is about to end asks for the report whatever the count
    const uintptr_t base = imageBase();
    bool wrote = false;
    for (int t = 0; t < kTables; ++t)
    {
        Table &table = g_tables[t];
        const uint64_t total = table.total.load(std::memory_order_relaxed);
        if (!forced && total < table.dumped.load(std::memory_order_relaxed) + kDumpEvery) continue;
        std::vector<std::pair<uint32_t, uintptr_t>> rows;
        for (const Slot &slot : table.slots)
        {
            const uintptr_t pc = slot.pc.load(std::memory_order_relaxed);
            if (pc) rows.emplace_back(slot.count.load(std::memory_order_relaxed), pc - base);
        }
        std::sort(rows.begin(), rows.end(), [](const auto &a, const auto &b){ return a.first > b.first; });
        char path[288];
        std::snprintf(path, sizeof path, "%s.%d", g_path, t + 1);
        if (FILE *f = std::fopen(path, "w"))
        {
            std::fprintf(f, "#samp tag=%d total=%llu lost=%u signals=%llu base=%llx\n", t + 1, (unsigned long long)total,
                         table.lost.load(std::memory_order_relaxed),
                         (unsigned long long)g_signals.load(std::memory_order_relaxed), (unsigned long long)base);
            for (size_t i = 0; i < rows.size() && i < 400; ++i)
                std::fprintf(f, "%u %llx\n", rows[i].first, (unsigned long long)rows[i].second);
#if defined(__PS5__)
            if (t == 0)
                for (const SystemPc &entry : g_systemPcs)
                    if (entry.pc.load(std::memory_order_relaxed))
                        std::fprintf(f, "#sys %llx %u\n", (unsigned long long)entry.pc.load(std::memory_order_relaxed),
                                     entry.count.load(std::memory_order_relaxed));
#else
            for (size_t i = 0; i < rows.size() && i < kCodeRows; ++i)
                if (rows[i].second > 0x1000u)
                {
                    const unsigned char *code = (const unsigned char *)(base + rows[i].second - kCodeBefore);
                    std::fprintf(f, "#code %llx", (unsigned long long)rows[i].second);
                    for (int b = 0; b < kCodeBytes; ++b) std::fprintf(f, " %02x", code[b]);
                    std::fputc('\n', f);
                }
#endif
            std::fclose(f);
            wrote = true;
        }
        table.dumped.store(total);
    }
    return wrote;
}
}   // namespace ps2x_sampler
