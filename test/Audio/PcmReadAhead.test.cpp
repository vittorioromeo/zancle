// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md

#include "Tst/Tst.hpp"

#include "Zancle/Audio/PcmReadAhead.hpp"

#include <chrono>
#include <thread>


TEST_CASE("[Audio] Read-ahead never blocks on a delayed decoder and discards stale blocks")
{
    struct Reader
    {
        za::Atomic<bool>                      started{false};
        za::Atomic<bool>                      ready{false};
        za::priv::PcmReadAhead<Reader>::Range decode(za::U64 pos, za::Vector<za::I16>& out)
        {
            started.storeRelease(true);
            while (!ready.loadAcquire())
                std::this_thread::yield();
            out.clear();
            out.emplaceBack(static_cast<za::I16>(pos));
            return {pos + 1u, pos + 1u};
        }
    } reader;

    using Queue = za::priv::PcmReadAhead<Reader>;
    Queue               queue(reader);
    Queue::Range        range{};
    za::Vector<za::I16> samples;
    const auto          deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    while (!reader.started.loadAcquire() && std::chrono::steady_clock::now() < deadline)
        std::this_thread::yield();

    const bool waiting           = reader.started.loadAcquire();
    const bool unexpectedlyReady = queue.consume(samples, range);
    queue.seek(10u);
    queue.seek(30u);
    reader.ready.storeRelease(true);
    REQUIRE(waiting);
    CHECK(!unexpectedlyReady);
    CHECK(queue.underruns() == 1u);
    for (int i = 30; i < 90; ++i)
    {
        samples.clear();
        while (!queue.consume(samples, range) && std::chrono::steady_clock::now() < deadline)
            std::this_thread::yield();
        REQUIRE(samples.size() == 1u);
        CHECK(samples[0] == i);
    }

    // Exercise both an idle producer with a full queue and a producer racing
    // this seek. The first accepted sample must match the new position exactly.
    for (int i = 100; i < 1100; ++i)
    {
        samples.clear();
        queue.seek(static_cast<za::U64>(i));
        while (!queue.consume(samples, range) && std::chrono::steady_clock::now() < deadline)
            std::this_thread::yield();
        REQUIRE(samples.size() == 1u);
        CHECK(samples[0] == i);
    }
}
