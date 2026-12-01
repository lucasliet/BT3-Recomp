// Host test for the asm fiber backend (ps2xRuntime/src/lib/ps2_fiber.cpp built with
// PS2X_FIBER_FORCE_ASM). The PS5 uses the same SysV x86-64 ABI, so a Linux/macOS x86-64 host
// exercises the exact switch code the console runs. Run through scripts/ps5/test-fiber-asm.sh.
#include "runtime/ps2_fiber.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace
{
    Ps2xFiber *g_main = nullptr;
    Ps2xFiber *g_worker = nullptr;
    volatile int g_observed = 0;

    // The counter lives on the fiber's own stack, so restoring a snapshot must rewind it.
    void counterEntry(void *)
    {
        volatile int counter = 0;
        volatile double acc = 1.0;   // keeps an SSE value live across switches
        for (;;)
        {
            counter = counter + 1;
            acc = acc * 1.5;
            g_observed = counter;
            ps2xFiberSwitch(g_worker, g_main);
        }
    }

    int fail(const char *what)
    {
        std::fprintf(stderr, "FAIL: %s\n", what);
        return 1;
    }
}

int main()
{
    setenv("PS2X_FIBERTEST", "1", 1);
    ps2xFiberSelfTest();

    g_main = ps2xFiberAdoptCurrent();
    g_worker = ps2xFiberCreate(&counterEntry, nullptr, 256u * 1024u);
    if (!g_main || !g_worker) return fail("create");

    for (int i = 0; i < 3; ++i) ps2xFiberSwitch(g_main, g_worker);
    if (g_observed != 3) return fail("three switches");

    const size_t size = ps2xFiberSnapshotSize(g_worker);
    if (size == 0) return fail("snapshot size");
    std::vector<unsigned char> blob(size);
    if (!ps2xFiberSnapshot(g_worker, blob.data(), blob.size())) return fail("snapshot");

    for (int i = 0; i < 5; ++i) ps2xFiberSwitch(g_main, g_worker);
    if (g_observed != 8) return fail("five more switches");

    if (!ps2xFiberRestore(g_worker, blob.data(), blob.size())) return fail("restore");
    ps2xFiberSwitch(g_main, g_worker);
    if (g_observed != 4) return fail("resume after restore should continue from 3");

    // A snapshot whose saved rsp does not match its live size must be refused.
    blob[48] ^= 0x10;
    if (ps2xFiberRestore(g_worker, blob.data(), blob.size())) return fail("corrupt snapshot accepted");

    std::printf("OK: asm fibers switch, snapshot (%zu bytes) and restore\n", size);
    return 0;
}
