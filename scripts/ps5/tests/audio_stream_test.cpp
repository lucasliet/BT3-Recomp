#include "runtime/ps2_audio.h"
#include "runtime/ps2_host_audio.h"
#include <cassert>

namespace
{
    struct FakeDevice
    {
        bool reject = false;
        uint32_t rate = 0;
        unsigned slots = 0;
        unsigned closes = 0;
        std::vector<int16_t> pcm;
    } device;
}

extern "C" int ps2xSeMenuBypassGet() { return 0; }

namespace ps2x_audio
{
    bool supportsDepth() { return true; }
    void stopSound(Sound) {}
    bool soundPlaying(Sound) { return false; }

    /** Accepts a stereo device at the requested rate, or returns zero on simulated failure. */
    Stream openStream(uint32_t rate, uint32_t channels, uint32_t frames, uint32_t depth)
    {
        assert(channels == 2 && frames == 2048 && depth == 2);
        if (device.reject) return 0;
        device.rate = rate;
        return 1;
    }

    void closeStream(Stream stream) { assert(stream == 1); ++device.closes; }
    void playStream(Stream stream) { assert(stream == 1); }
    bool streamProcessed(Stream stream) { return stream == 1 && device.slots > 0; }

    /** Captures one interleaved chunk and consumes a free output slot. */
    void updateStream(Stream stream, const int16_t *pcm, uint32_t frames)
    {
        assert(stream == 1 && device.slots && frames == 2048);
        --device.slots;
        device.pcm.assign(pcm, pcm + frames * 2);
    }
}

/** Checks late right-channel arrival, device backpressure and credit before playback. */
void shouldCreditOnlySubmittedStereoFrames()
{
    PS2AudioBackend audio;
    audio.setAudioReady(true);
    audio.setMusicVolume(1);
    const std::vector<int16_t> left(8192, 321), right(8192, -123);
    device.slots = 1;
    audio.onStreamPcm(0, left.data(), left.size(), 48000);
    audio.serviceStreams();
    assert(!audio.streamProgress(0).started && device.rate == 0);

    audio.onStreamPcm(1, right.data(), right.size(), 48000);
    audio.serviceStreams();
    audio.serviceStreams();

    assert(device.rate == 48000 && device.pcm.size() == 4096);
    for (size_t i = 0; i < device.pcm.size(); i += 2)
        assert(device.pcm[i] == 321 && device.pcm[i + 1] == -123);
    for (unsigned id : {0u, 1u})
    {
        const auto progress = audio.streamProgress(id);
        assert(progress.started && progress.pending == 6144 && progress.consumedSamples == 2048);
    }
}

/** Checks that a failed movie-to-music reopen preserves both channels until the next service. */
void shouldRecoverWhenMusicDeviceInitiallyFails()
{
    device = {};
    PS2AudioBackend audio;
    audio.setAudioReady(true);
    const std::vector<int16_t> samples(8192, 42);
    device.slots = 4;
    for (unsigned id : {0u, 1u}) audio.onStreamPcm(id, samples.data(), samples.size(), 48000);
    audio.serviceStreams();
    assert(device.rate == 48000 && !device.slots);

    device.reject = true;
    device.slots = 1;
    for (unsigned id : {0u, 1u}) audio.onStreamPcm(id, samples.data(), samples.size(), 24000);
    audio.serviceStreams();
    for (unsigned id : {0u, 1u})
    {
        const auto progress = audio.streamProgress(id);
        assert(!progress.started && progress.pending == 8192 && progress.consumedSamples == 8192);
    }

    device.reject = false;
    audio.serviceStreams();
    assert(device.closes == 1 && device.rate == 24000 && !device.slots);
    for (unsigned id : {0u, 1u})
    {
        const auto progress = audio.streamProgress(id);
        assert(progress.started && progress.pending == 6144 && progress.consumedSamples == 10240);
    }
}

int main()
{
    shouldCreditOnlySubmittedStereoFrames();
    shouldRecoverWhenMusicDeviceInitiallyFails();
}
