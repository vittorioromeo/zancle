// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md

// This executable compiles its own playback callback against miniaudio's
// null backend. The instrumentation is confined to this translation unit.
#include <miniaudio.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <new>
#include <thread>

#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifndef MA_ENABLE_NULL
    #error This benchmark requires the null backend
#endif

namespace mixerProbe
{
constexpr unsigned count = 1800;
using Clock              = std::chrono::steady_clock;
std::atomic<bool>     enabled{};
std::atomic<unsigned> filled{};
thread_local bool     mixing{};
unsigned              allocations{};
unsigned              reads{};
unsigned              frames{};
long long             times[count]{};

ma_result measure(ma_engine* engine, void* output, ma_uint64 frameCount, ma_uint64* framesRead)
{
    const auto index = filled.load(std::memory_order_relaxed);
    if (index >= count || !enabled.load(std::memory_order_acquire))
        return ma_engine_read_pcm_frames(engine, output, frameCount, framesRead);

    frames            = static_cast<unsigned>(frameCount);
    mixing            = true;
    const auto start  = Clock::now();
    const auto result = ma_engine_read_pcm_frames(engine, output, frameCount, framesRead);
    times[index]      = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
    mixing            = false;
    filled.store(index + 1, std::memory_order_release);
    return result;
}
} // namespace mixerProbe

void* operator new(std::size_t n)
{
    if (mixerProbe::mixing)
        ++mixerProbe::allocations;
    if (auto* ptr = std::malloc(n ? n : 1))
        return ptr;
    std::abort();
}
void operator delete(void* ptr) noexcept
{
    std::free(ptr);
}
void operator delete(void* ptr, std::size_t) noexcept
{
    std::free(ptr);
}

#define ma_engine_read_pcm_frames mixerProbe::measure
#include "Zancle/Audio/MiniaudioUnity.cpp"
#undef ma_engine_read_pcm_frames

#include "Zancle/IO/FileInputStream.hpp"
#include "Zancle/IO/Path.hpp"

namespace
{
struct DelayedStream final : za::InputStream
{
    za::FileInputStream   file = za::FileInputStream::open("test/Audio/killdeer.wav").value();
    std::atomic<unsigned> calls{};

    za::Optional<za::SizeT> read(void* data, za::SizeT size) override
    {
        if (mixerProbe::enabled.load(std::memory_order_acquire))
        {
            if (mixerProbe::mixing)
                ++mixerProbe::reads;
            std::this_thread::sleep_for(std::chrono::milliseconds(++calls % 20 == 0 ? 105 : 2));
        }
        return file.read(data, size);
    }
    za::Optional<za::SizeT> seek(za::SizeT pos) override
    {
        return file.seek(pos);
    }
    za::Optional<za::SizeT> tell() override
    {
        return file.tell();
    }
    za::Optional<za::SizeT> getSize() override
    {
        return file.getSize();
    }
};
} // namespace

int main(int argc, char** argv)
{
    using namespace mixerProbe;
    auto               context = za::AudioContext::create().value();
    za::PlaybackDevice device{za::AudioContext::getDefaultPlaybackDeviceHandle().value()};
    auto               pcm = za::SoundBuffer::loadFromFile("test/Audio/ding.flac").value();
    za::Sound          a(device, pcm), b(device, pcm), c(device, pcm), d(device, pcm);
    for (auto* voice : {&a, &b, &c, &d})
    {
        voice->setLooping(true);
        if (!voice->play())
            return 1;
    }

    DelayedStream source;
    auto          reader = za::MusicReader::openFromStream(source).value();
    za::Music     music(device, reader);
    music.setLooping(true);
    // Give the worker a head start to separate startup from sustained starvation.
    if (argc == 2 && std::strcmp(argv[1], "--preload") == 0)
        std::this_thread::sleep_for(std::chrono::milliseconds(200));

    enabled.store(true, std::memory_order_release);
    if (!music.play())
        return 2;

    const auto deadline = Clock::now() + std::chrono::seconds(30);
    while (filled.load(std::memory_order_acquire) < count)
    {
        if (Clock::now() > deadline)
            return 3;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    enabled.store(false, std::memory_order_release);

    std::sort(times, times + count);
    std::printf("frames=%u rate=%u callbacks=%u reads=%u mixer_reads=%u new=%u median=%.2fus p99=%.2fus max=%.2fus",
                frames,
                device.getSampleRate(),
                count,
                source.calls.load(),
                reads,
                allocations,
                times[count / 2] / 1000.,
                times[count * 99 / 100 - 1] / 1000.,
                times[count - 1] / 1000.);
#ifndef ZA_BENCHMARK_BASELINE
    std::printf(" underruns=%u", music.getUnderrunCount());
#endif
    std::puts("");
    return source.calls.load() == 0 ? 4 : 0;
}
