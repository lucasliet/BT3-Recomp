#include "runtime/boot_stall_report.h"
#include "runtime/boot_stall_watch.h"

#include <cassert>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    using Stall = ps2x::BootStallWatch::Stall;
    using Watch = ps2x::BootStallWatch;

    constexpr uint32_t kFrozen = Watch::kFrozenAfterSeconds;
    constexpr uint32_t kStarved = Watch::kStarvedAfterSeconds;

    // The console's black-screen stall: the guest parks in SleepThread before its first frame while
    // the host keeps presenting. A frozen guest must never be read as a starving disc queue.
    void frozenStallDumpsEveryEightSecondsAndStopsAfterThree()
    {
        Watch watch;
        std::vector<uint32_t> dumps;
        assert(watch.note(100u, 0u, 60u, true) == Stall::None);   // reference call
        for (uint32_t second = 1u; second <= 40u; ++second)
            if (watch.note(100u, 0u, 60u, true) == Stall::Frozen)
                dumps.push_back(second);
        assert((dumps == std::vector<uint32_t>{kFrozen, 2u * kFrozen, 3u * kFrozen}));
        assert(watch.lastStall() == Stall::Frozen && watch.elapsed() == 40u);
    }

    // Progress cancels the count: a guest that starts rendering again gets a full window before the
    // next dump, and the three-dump budget is not spent on the same stall.
    void renderingAgainCancelsTheFrozenCount()
    {
        Watch watch;
        assert(watch.note(100u, 0u, 60u, true) == Stall::None);
        for (uint32_t second = 1u; second < kFrozen; ++second)
            assert(watch.note(100u, 0u, 60u, true) == Stall::None);

        uint64_t frames = 0u;
        for (uint32_t second = 0u; second < 5u; ++second)
            assert(watch.note(100u + second, ++frames, 60u, true) == Stall::None);

        std::vector<uint32_t> dumps;
        for (uint32_t second = 1u; second <= 2u * kFrozen + 1u; ++second)
            if (watch.note(200u, frames, 60u, true) != Stall::None)
                dumps.push_back(second);
        assert((dumps == std::vector<uint32_t>{kFrozen + 1u, 2u * kFrozen + 1u}));
    }

    // The console's loading stall: the minigame animates, so the guest frame counter keeps going,
    // while the disc queue never issues another read and the game never leaves its boot state.
    void starvedStallDumpsWhileTheOpeningLoadSpins()
    {
        Watch watch;
        uint64_t frames = 5000u;
        assert(watch.note(1000u, frames, 427u, true) == Stall::None);
        std::vector<uint32_t> dumps;
        for (uint32_t second = 1u; second <= 3u * kStarved; ++second)
            if (watch.note(1000u + second, ++frames, 427u, true) == Stall::Starved)
                dumps.push_back(second);
        assert((dumps == std::vector<uint32_t>{kStarved, 2u * kStarved, 3u * kStarved}));
        assert(watch.lastStall() == Stall::Starved && watch.elapsed() == 3u * kStarved);
    }

    // A fight or a menu is not a stall: the disc sits idle there for as long as the player likes.
    void anIdleDiscQueueIsNotAStallOnceTheGameHasLoaded()
    {
        Watch watch;
        uint64_t frames = 10000u;
        assert(watch.note(0u, frames, 0u, false) == Stall::None);
        for (uint32_t second = 1u; second <= 600u; ++second)
            assert(watch.note(second, ++frames, 0u, false) == Stall::None);
    }

    // Leaving the boot state ends the loader watch: the disc may sit idle from then on. The guest
    // keeps rendering here, so nothing else can fire.
    void leavingTheBootStateCancelsTheStarvedCount()
    {
        Watch watch;
        uint64_t frames = 5000u;
        assert(watch.note(0u, frames, 427u, true) == Stall::None);
        for (uint32_t second = 1u; second < kStarved; ++second)
            assert(watch.note(second, ++frames, 427u, true) == Stall::None);

        for (uint32_t second = 0u; second < 10u * kStarved; ++second)
            assert(watch.note(100u + second, ++frames, 427u, false) == Stall::None);
    }

    // Feeds the watch `seconds` host seconds of a loading game that keeps rendering while the disc
    // counter stays at `reads`. Returns the timeline seconds (1-based, 1 = first observation) at which
    // a dump was requested together with the duration each reported.
    std::vector<std::pair<uint32_t, uint32_t>> runLoading(Watch &watch, uint64_t reads, uint32_t seconds)
    {
        assert(watch.note(0u, 0u, reads, true) == Stall::None);   // reference call, not an observation
        std::vector<std::pair<uint32_t, uint32_t>> dumps;
        for (uint32_t second = 1u; second <= seconds; ++second)
            if (watch.note(second, second, reads, true) == Stall::Starved)
                dumps.emplace_back(second, watch.elapsed());
        return dumps;
    }

    // The console's loading stall: the minigame animates and the disc queue goes idle for good.
    void loaderWatchDumpsTwelveSecondsAfterTheLastRead()
    {
        Watch watch;
        assert((runLoading(watch, 427u, 3u * kStarved) ==
                std::vector<std::pair<uint32_t, uint32_t>>{{kStarved, kStarved}, {2u * kStarved, 2u * kStarved},
                                                          {3u * kStarved, 3u * kStarved}}));
        assert(watch.lastStall() == Stall::Starved);
    }

    // The budget is three dumps per session: a stall the player leaves for minutes is not re-dumped.
    void loaderWatchStopsAfterThreeDumps()
    {
        Watch watch;
        assert(runLoading(watch, 427u, 10u * kStarved).size() == 3u);
    }

    // A frozen guest is the Frozen symptom on its own: its idle disc queue must not also be counted
    // as a starving loader, which spent the dump budget by 16 s and misreported the stall.
    void aFrozenGuestIsNeverReportedAsStarved()
    {
        Watch watch;
        assert(watch.note(100u, 0u, 60u, true) == Stall::None);
        std::vector<std::pair<uint32_t, Stall>> dumps;
        for (uint32_t second = 1u; second <= 4u * kFrozen; ++second)
            if (const Stall stall = watch.note(100u, 0u, 60u, true); stall != Stall::None)
                dumps.emplace_back(second, stall);
        const std::vector<std::pair<uint32_t, Stall>> expected = {
            {kFrozen, Stall::Frozen}, {2u * kFrozen, Stall::Frozen}, {3u * kFrozen, Stall::Frozen}};
        assert(dumps == expected);
    }

    void reportNamesTheSymptomAndTheHandshakeWords()
    {
        const ps2x::SoundHandshake handshake{1u, 1u, 0u, 0u, 3u};
        char line[320];
        ps2x::formatBootStall(line, sizeof line, Stall::Starved, 12u, 0x2b0b00u, 0u, 427u, handshake);
        const std::string starved(line);
        assert(starved.find("[bootwatch] no disc read for 12 s (pc=0x2b0b00, swaps=0, disc reads=427)") == 0u);
        assert(starved.find("countdown(2c9f14)=1 handshake(2c9f54)=1 ready(2c9fc8)=0 adxq(2d50f4)=0 state(2d184c)=3") != std::string::npos);
        assert(starved.find("dumping guest threads\n") != std::string::npos);

        ps2x::formatBootStall(line, sizeof line, Stall::Frozen, 8u, 0x293730u, 5u, 60u, handshake);
        assert(std::string(line).find("no guest frame for 8 s (pc=0x293730, swaps=5, disc reads=60)") != std::string::npos);
    }

    void handshakeReaderFollowsTheDocumentedAddresses()
    {
        constexpr size_t kBytes = 32u * 1024u * 1024u;   // the guest RAM size: the handshake lives near 2.9 MB
        std::vector<uint8_t> ram(kBytes, 0u);
        const uint32_t values[5] = {1u, 2u, 3u, 4u, 5u};
        const uint32_t addresses[5] = {0x2c9f14u, 0x2c9f54u, 0x2c9fc8u, 0x2d50f4u, 0x2d184cu};
        for (int i = 0; i < 5; ++i)
            std::memcpy(ram.data() + addresses[i], &values[i], 4u);
        const auto reader = [](void *context, uint32_t address) -> const uint8_t * {
            return address + 4u <= kBytes ? static_cast<const uint8_t *>(context) + address : nullptr;
        };

        const ps2x::SoundHandshake handshake = ps2x::readSoundHandshake(ram.data(), reader);

        assert(handshake.countdown == 1u && handshake.handshake == 2u && handshake.ready == 3u);
        assert(handshake.adxQueue == 4u && handshake.state == 5u);

        // An address the reader cannot serve is reported as unreadable, not as zero.
        const ps2x::SoundHandshake unreadable = ps2x::readSoundHandshake(ram.data(), [](void *, uint32_t) { return static_cast<const uint8_t *>(nullptr); });
        assert(unreadable.countdown == 0xffffffffu && unreadable.state == 0xffffffffu);
    }
}

int main()
{
    frozenStallDumpsEveryEightSecondsAndStopsAfterThree();
    renderingAgainCancelsTheFrozenCount();
    starvedStallDumpsWhileTheOpeningLoadSpins();
    anIdleDiscQueueIsNotAStallOnceTheGameHasLoaded();
    leavingTheBootStateCancelsTheStarvedCount();
    loaderWatchDumpsTwelveSecondsAfterTheLastRead();
    loaderWatchStopsAfterThreeDumps();
    aFrozenGuestIsNeverReportedAsStarved();
    reportNamesTheSymptomAndTheHandshakeWords();
    handshakeReaderFollowsTheDocumentedAddresses();
    return 0;
}
