#pragma once

#include <cstdint>

namespace ps2x
{
    // [bootwatch] Decides when a boot/loading stall deserves a guest-thread dump. Called once per
    // host second with counters that only increase; the host present loop keeps running while the
    // guest is stuck, so this sees stalls that the guest-side notify.request poll never reaches.
    //
    // Two stalls were captured on the console, and one counter cannot see both:
    //  - Frozen: the guest parks before its first frame (SleepThread, sceGsSyncV). Frames stop, so
    //    "frames did not advance" is the symptom.
    //  - Starved: the opening loader spins in its minigame, the frame counter keeps going, and the disc
    //    queue goes idle (the directory scan halted at lbn 0xaec7c and no sceCdRead was ever issued
    //    again). "Disc reads did not advance while the game is still loading" is the symptom.
    //
    // The disc being idle is normal in a menu or a fight, so the starved check only runs while the
    // caller reports the game as still loading (its top-level state has not left the boot phase).
    class BootStallWatch
    {
    public:
        enum class Stall : uint8_t
        {
            None,
            Frozen,
            Starved,
        };

        static constexpr uint32_t kFrozenAfterSeconds = 8u;
        static constexpr uint32_t kStarvedAfterSeconds = 12u;
        static constexpr uint32_t kMaxDumps = 3u;

        // Returns the stall to dump on this call, or None. Dumps at most kMaxDumps times.
        // `stillLoading`: the game has not finished its opening load yet.
        Stall note(uint64_t swaps, uint64_t guestFrames, uint64_t discReads, bool stillLoading)
        {
            // The first call only takes a reference: compared against the zero-initialized counters it
            // would count one second of "no progress" that never happened.
            const bool progress = !m_started || swaps != m_prevSwaps || guestFrames != m_prevGuestFrames;
            m_started = true;
            m_prevSwaps = swaps;
            m_prevGuestFrames = guestFrames;
            m_frozenSeconds = progress ? 0u : m_frozenSeconds + 1u;

            // The disc being idle only means something while the guest is still running: a frozen
            // guest (frames stopped) is the Frozen symptom and must not also be counted as starved.
            if (!stillLoading || !progress || discReads != m_prevDiscReads)
                m_starvedSeconds = 0u;
            else
                ++m_starvedSeconds;
            m_prevDiscReads = discReads;

            if (m_dumps >= kMaxDumps)
                return Stall::None;

            const bool frozen = m_frozenSeconds != 0u && m_frozenSeconds % kFrozenAfterSeconds == 0u;
            const bool starved = m_starvedSeconds != 0u && m_starvedSeconds % kStarvedAfterSeconds == 0u;
            if (frozen)
            {
                ++m_dumps;
                m_last = Stall::Frozen;
                return Stall::Frozen;
            }
            if (starved)
            {
                ++m_dumps;
                m_last = Stall::Starved;
                return Stall::Starved;
            }
            return Stall::None;
        }

        // The stall the last dump was for.
        Stall lastStall() const
        {
            return m_last;
        }

        // Seconds the stall reported by the last note() has lasted, for the log line.
        uint32_t elapsed() const
        {
            return m_last == Stall::Frozen ? m_frozenSeconds : m_starvedSeconds;
        }

    private:
        bool m_started = false;
        uint64_t m_prevSwaps = 0u;
        uint64_t m_prevGuestFrames = 0u;
        uint64_t m_prevDiscReads = 0u;
        uint32_t m_frozenSeconds = 0u;
        uint32_t m_starvedSeconds = 0u;
        uint32_t m_dumps = 0u;
        Stall m_last = Stall::None;
    };
}
