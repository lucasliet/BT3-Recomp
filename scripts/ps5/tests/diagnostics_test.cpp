#include "runtime/ps2_diagnostics.h"
#include <cassert>

/** Checks startup defaults and explicit overrides in an isolated host process. */
int main()
{
    constexpr auto flag = "PS2X_FRAMEPROF";
    static_assert(!ps2x::startupTracingEnabled(0));
    static_assert(ps2x::startupTracingEnabled(2));
    unsetenv(flag);
    assert(!ps2x::optInTraceEnabled(flag));
    setenv(flag, "1", 1);
    assert(ps2x::optInTraceEnabled(flag));
    setenv(flag, "0", 1);
    assert(!ps2x::optInTraceEnabled(flag));
    unsetenv(flag);
#if defined(__PS5__)
    static_assert(!ps2x::startupTracingEnabled(1));
    assert(!ps2x::periodicTraceEnabled(flag));
    setenv(flag, "1", 1);
    assert(ps2x::periodicTraceEnabled(flag));
    setenv(flag, "0", 1);
    assert(!ps2x::periodicTraceEnabled(flag));
#else
    static_assert(ps2x::startupTracingEnabled(1));
    assert(ps2x::periodicTraceEnabled(flag));
#endif
}
