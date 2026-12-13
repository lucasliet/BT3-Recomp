#include "ps2_log.h"
#include <cassert>

#ifndef RUNTIME_LOG_EXPECTED
#error "RUNTIME_LOG_EXPECTED must be 0 or 1"
#endif

#if PS2_RUNTIME_LOGS
static_assert(RUNTIME_LOG_EXPECTED == 1);
#else
static_assert(RUNTIME_LOG_EXPECTED == 0);
#endif

/** Verifies both the default log level and the explicit zero-valued override. */
int main()
{
    ps2_log::clear_runtime_log_entries();
    RUNTIME_LOG("trace");
    assert(ps2_log::snapshot_runtime_log_entries().size() == RUNTIME_LOG_EXPECTED);
}
