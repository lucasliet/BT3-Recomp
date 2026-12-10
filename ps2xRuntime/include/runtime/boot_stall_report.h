#pragma once

#include "runtime/boot_stall_watch.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace ps2x
{
    // [bootwatch] The sound handshake the BT3 loader waits on (addresses from the [sndtrace] tracer in
    // ps2_runtime.cpp). Printed with the stall dump because the loading stall is the main thread
    // waiting for the sound service thread, which sleeps and is never woken on the console.
    struct SoundHandshake
    {
        uint32_t countdown;   // 0x2c9f14: sound-init countdown, sticks at 1 when init never completes
        uint32_t handshake;   // 0x2c9f54: the flag FUN_0026cc38 spins on until the service thread clears it
        uint32_t ready;       // 0x2c9fc8: sound-ready gate the fight loader spins on
        uint32_t adxQueue;    // 0x2d50f4: ADX work-queue byte FUN_0027e938 polls
        uint32_t state;       // 0x2d184c
    };

    // Maps a guest address to host memory, or nullptr when it is outside the guest RAM.
    using GuestWordReader = const uint8_t *(*)(void *context, uint32_t address);

    // Reads the handshake words; a word whose address cannot be read is reported as 0xffffffffu.
    inline SoundHandshake readSoundHandshake(void *context, GuestWordReader reader)
    {
        const uint32_t addresses[5] = {0x2c9f14u, 0x2c9f54u, 0x2c9fc8u, 0x2d50f4u, 0x2d184cu};
        uint32_t words[5] = {};
        for (int i = 0; i < 5; ++i)
        {
            const uint8_t *pointer = reader(context, addresses[i]);
            if (pointer)
                std::memcpy(&words[i], pointer, 4u);
            else
                words[i] = 0xffffffffu;
        }
        return SoundHandshake{words[0], words[1], words[2], words[3], words[4]};
    }

    // Writes the one-line report of a stall. Returns the number of characters written.
    inline int formatBootStall(char *buffer, size_t capacity, BootStallWatch::Stall stall, uint32_t seconds,
                               uint32_t programCounter, uint64_t swaps, uint64_t discReads,
                               const SoundHandshake &handshake)
    {
        const char *symptom = stall == BootStallWatch::Stall::Frozen ? "guest frame" : "disc read";
        return std::snprintf(buffer, capacity,
                             "[bootwatch] no %s for %u s (pc=0x%x, swaps=%llu, disc reads=%llu); "
                             "sound: countdown(2c9f14)=%u handshake(2c9f54)=%u ready(2c9fc8)=%u "
                             "adxq(2d50f4)=%u state(2d184c)=%u; dumping guest threads\n",
                             symptom, seconds, programCounter, (unsigned long long)swaps,
                             (unsigned long long)discReads, handshake.countdown, handshake.handshake,
                             handshake.ready, handshake.adxQueue, handshake.state);
    }
}
