#pragma once
// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md

#include "Zancle/Concurrency/Atomic.hpp"
#include "Zancle/Concurrency/Thread.hpp"

#include "Zancle/Container/Vector.hpp"

#include "Zancle/Base/IntTypes.hpp"
#include "Zancle/Base/Swap.hpp"

namespace za::priv
{
////////////////////////////////////////////////////////////
/// One decoder thread and one mixer consumer. The reader and its source
/// must outlive the queue. Only the producer resizes sample storage.
template <typename Reader>
class PcmReadAhead
{
public:
    struct Range
    {
        U64 end;  //!< Position just after these samples
        U64 next; //!< Predicted next position, including any loop
    };

private:
    struct Block
    {
        Vector<I16> samples;
        U64         generation{};
        Range       range{};
    };

    static constexpr U32 capacity = 4;
    Block                m_blocks[capacity];
    Atomic<U32>          m_read{0};
    Atomic<U32>          m_write{0};
    Atomic<U64>          m_generation{0};
    Atomic<U64>          m_target{0};
    Atomic<U32>          m_signal{0};
    Atomic<bool>         m_stopping{false};
    Atomic<U32>          m_underruns{0};
    Thread               m_worker; // Construct last, join before reclaiming storage

    void wake()
    {
        m_signal.fetchAddRelease(1);
        m_signal.notifyOne();
    }

    void produce(Reader& reader)
    {
        U64  offset     = 0;
        U64  generation = 0;
        U32  write      = 0;
        bool atEnd      = false;
        for (;;)
        {
            const auto signal = m_signal.loadAcquire();
            if (m_stopping.loadAcquire())
                return;

            const auto requested = m_generation.loadAcquire();
            if (generation != requested)
            {
                generation = requested;
                offset     = m_target.loadRelaxed();
                atEnd      = false;
            }

            if (atEnd || write - m_read.loadAcquire() == capacity)
            {
                m_signal.waitOnceAcquire(signal);
                continue;
            }

            auto& block      = m_blocks[write % capacity];
            block.generation = generation;
            block.range      = reader.decode(offset, block.samples);
            offset           = block.range.next;
            atEnd            = block.samples.empty();
            m_write.storeRelease(++write);
        }
    }

public:
    explicit PcmReadAhead(Reader& reader) : m_worker([this, &reader] { produce(reader); })
    {
    }

    ~PcmReadAhead()
    {
        m_stopping.storeRelease(true);
        wake();
        m_worker.join();
    }

    void seek(U64 sample)
    {
        // Snapshot the old tail before publishing the seek. Otherwise a fast
        // producer can publish the first new block before we discard the old ones.
        const auto oldTail = m_write.loadAcquire();
        m_target.storeRelaxed(sample);
        m_generation.fetchAddRelease(1);
        // Drop completed old blocks. A decode still in flight is tagged and
        // discarded by consume() when the producer eventually publishes it.
        m_read.storeRelease(oldTail);
        wake();
    }

    [[nodiscard]] bool consume(Vector<I16>& output, Range& range)
    {
        auto       read       = m_read.loadRelaxed();
        const auto write      = m_write.loadAcquire();
        const auto generation = m_generation.loadRelaxed();
        while (read != write)
        {
            auto&      block = m_blocks[read % capacity];
            const bool valid = block.generation == generation;
            if (valid)
            {
                range = block.range;
                genericSwap(output, block.samples);
            }
            m_read.storeRelease(++read);
            wake();
            if (valid)
                return true;
        }

        m_underruns.fetchAddRelaxed(1);
        return false;
    }

    [[nodiscard]] U32 underruns() const
    {
        return m_underruns.loadRelaxed();
    }
};
} // namespace za::priv
