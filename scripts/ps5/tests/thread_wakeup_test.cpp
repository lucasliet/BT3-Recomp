#include "ps2_runtime.h"
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include "Kernel/Syscalls/Helpers/State.h"
#include <cassert>

/** Verifies that wake-before-resume leaves one credit and a suspended state. */
void shouldWakeSuspendedSleepWithOneCredit()
{
    // Given
    ThreadInfo info{};
    info.status = THS_WAITSUSPEND;
    info.waitType = TSW_SLEEP;
    info.waitId = 7;
    info.suspendCount = 1;

    // When
    const bool woke = wakeSleepingThread(info);

    // Then
    assert(woke);
    assert(info.status == THS_SUSPEND);
    assert(info.waitType == TSW_NONE);
    assert(info.waitId == 0);
    assert(info.wakeupCount == 1);
    assert(info.suspendCount == 1);
}

/** Verifies the normal unsuspended sleep transition. */
void shouldWakeUnsuspendedSleepAsReady()
{
    // Given
    ThreadInfo info{};
    info.status = THS_WAIT;
    info.waitType = TSW_SLEEP;

    // When
    const bool woke = wakeSleepingThread(info);

    // Then
    assert(woke);
    assert(info.status == THS_READY);
    assert(info.waitType == TSW_NONE);
    assert(info.wakeupCount == 1);
}

/** Verifies that another wait kind does not receive a sleep credit. */
void shouldNotWakeThreadWaitingForAnotherObject()
{
    // Given
    ThreadInfo info{};
    info.status = THS_WAITSUSPEND;
    info.waitType = TSW_SEMA;
    info.waitId = 9;
    info.suspendCount = 2;

    // When
    const bool woke = wakeSleepingThread(info);

    // Then
    assert(!woke);
    assert(info.status == THS_WAITSUSPEND);
    assert(info.waitType == TSW_SEMA);
    assert(info.waitId == 9);
    assert(info.wakeupCount == 0);
    assert(info.suspendCount == 2);
}

/** Runs the sleep/wakeup state regression tests. */
int main()
{
    shouldWakeSuspendedSleepWithOneCredit();
    shouldWakeUnsuspendedSleepAsReady();
    shouldNotWakeThreadWaitingForAnotherObject();
}
