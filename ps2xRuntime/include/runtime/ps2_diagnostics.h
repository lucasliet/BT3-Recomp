#pragma once

#include <cstdlib>

namespace ps2x
{
/** Returns whether the startup log level requests branch, scheduler and memory card traces. */
inline constexpr bool startupTracingEnabled(int level)
{
#if defined(__PS5__)
    return level >= 2;
#else
    return level >= 1;
#endif
}

/** Returns whether an optional diagnostic was explicitly enabled. */
inline bool optInTraceEnabled(const char *name)
{
    const char *value = std::getenv(name);
    return value && value[0] && value[0] != '0';
}

/** Returns whether a periodic diagnostic is enabled, preserving desktop defaults. */
inline bool periodicTraceEnabled(const char *name)
{
#if defined(__PS5__)
    const char *value = std::getenv(name);
    return value && value[0] && value[0] != '0';
#else
    (void)name;
    return true;
#endif
}
}
