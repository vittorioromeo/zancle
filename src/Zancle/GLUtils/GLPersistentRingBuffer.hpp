#pragma once
// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Config.hpp" // IWYU pragma: keep

#include "Zancle/GLUtils/FenceUtils.hpp"
#include "Zancle/GLUtils/GLFenceSync.hpp"
#include "Zancle/GLUtils/GLPersistentBuffer.hpp"
#include "Zancle/GLUtils/GlContext.hpp"

#include "Zancle/Container/SmallVector.hpp"

#include "Zancle/Base/Assert.hpp"
#include "Zancle/Base/SizeT.hpp"


namespace za
{
////////////////////////////////////////////////////////////
/// \brief Linear persistent storage with explicit reuse at drain().
///
/// Offsets stay stable until drain. Draws in one GL command stream are
/// ordered, so only its latest fence is needed. Different contexts may
/// progress independently and must each finish before storage is reused.
////////////////////////////////////////////////////////////
template <typename TBufferObject>
class [[nodiscard]] GLPersistentRingBuffer
{
private:
    ////////////////////////////////////////////////////////////
    struct Submission
    {
        unsigned int      contextId;
        priv::GLFenceSync fence;
    };

    GLPersistentBuffer<TBufferObject> m_persistentBuffer;
    za::SizeT                         m_writeCursor{0u};      //!< next bump-allocation position
    za::SizeT                         m_lastCommitCursor{0u}; //!< writeCursor at the last `commit()`


    ////////////////////////////////////////////////////////////
    za::SmallVector<Submission, 2> m_submissions;

    void waitForSubmissions()
    {
        for (auto& submission : m_submissions)
            priv::waitOnFence(submission.fence);
        m_submissions.clear();
    }

    [[gnu::cold, gnu::noinline]] void growInternalStorage(TBufferObject& obj, const za::SizeT byteCount)
    {
        m_persistentBuffer.reserve(obj, m_writeCursor + byteCount, /* preserveByteCount */ m_writeCursor);
    }


public:
    ////////////////////////////////////////////////////////////
    GLPersistentRingBuffer() = default;

    ////////////////////////////////////////////////////////////
    GLPersistentRingBuffer(const GLPersistentRingBuffer&)            = delete;
    GLPersistentRingBuffer& operator=(const GLPersistentRingBuffer&) = delete;


    ////////////////////////////////////////////////////////////
    /// \brief Move constructor
    ///
    /// Transfers the persistent-buffer metadata, fence markers, and
    /// cursor state to the new ring buffer, leaving `rhs` empty.
    ///
    /// \warning The associated `TBufferObject` is not owned by this type.
    /// The caller must move that buffer object in lockstep with the ring
    /// buffer so the transferred mapping metadata and fences continue to
    /// refer to the correct GL object.
    ///
    /// \warning The move itself does not perform any cleanup of the
    /// underlying GL mapping. Lifetime management remains the
    /// responsibility of the owning type.
    ///
    ////////////////////////////////////////////////////////////
    GLPersistentRingBuffer(GLPersistentRingBuffer&&) noexcept = default;


    ////////////////////////////////////////////////////////////
    /// \brief Move-assign the persistent-buffer metadata, fence markers,
    /// and cursor state
    ///
    /// Leaves `rhs` empty after the transfer.
    ///
    /// \warning The destination must already have been cleaned up by the
    /// owning type via `destroy(obj)` or an equivalent path before this
    /// assignment. `GLPersistentRingBuffer` cannot safely release the old
    /// mapping on its own because it does not own the associated
    /// `TBufferObject`.
    ///
    /// \warning As with the move constructor, the caller must move the
    /// matching `TBufferObject` in lockstep so the transferred metadata
    /// continues to describe the correct GL buffer object.
    ///
    ////////////////////////////////////////////////////////////
    GLPersistentRingBuffer& operator=(GLPersistentRingBuffer&&) noexcept = default;


    ////////////////////////////////////////////////////////////
    /// \brief Release the fence handles and unmap the persistent buffer
    ///
    /// Must be called before the owning object is destroyed. Safe to
    /// call on a default-constructed instance (no-op) or twice in a row.
    ///
    ////////////////////////////////////////////////////////////
    void destroy(TBufferObject& obj)
    {
        m_submissions.clear();

        m_writeCursor      = 0u;
        m_lastCommitCursor = 0u;

        m_persistentBuffer.unmapIfNeeded(obj);
    }


    ////////////////////////////////////////////////////////////
    [[nodiscard, gnu::always_inline]] void* data()
    {
        return m_persistentBuffer.data();
    }


    ////////////////////////////////////////////////////////////
    [[nodiscard, gnu::always_inline]] const void* data() const
    {
        return m_persistentBuffer.data();
    }


    ////////////////////////////////////////////////////////////
    [[nodiscard, gnu::always_inline]] za::SizeT capacity() const
    {
        return m_persistentBuffer.capacity();
    }


    ////////////////////////////////////////////////////////////
    /// \brief Flush a mapped byte range so the GPU can see the writes
    ///
    ////////////////////////////////////////////////////////////
    [[gnu::always_inline]] void flushBytesToGPU(const TBufferObject& obj, const za::SizeT byteOffset, const za::SizeT byteCount) const
    {
        m_persistentBuffer.flushBytesToGPU(obj, byteOffset, byteCount);
    }


    ////////////////////////////////////////////////////////////
    /// \brief Ensure the underlying storage can hold `byteCount` bytes without advancing the write cursor
    ///
    /// Used by callers that want to preallocate capacity ahead of time
    /// without staging any new writes yet. If a grow remaps the buffer,
    /// any currently live bytes (`[0, writeCursor)`) are preserved via a
    /// server-side copy inside `reserve` and stay visible to the GPU.
    ///
    ////////////////////////////////////////////////////////////
    void reserveCapacity(TBufferObject& obj, const za::SizeT byteCount)
    {
        reclaim();

        if (m_persistentBuffer.capacity() >= byteCount)
            return;

        m_persistentBuffer.reserve(obj, byteCount, /* preserveByteCount */ m_writeCursor);
    }


    ////////////////////////////////////////////////////////////
    /// \brief Bump-allocate `byteCount` bytes and return the write offset
    ///
    /// On overflow, wait for the in-flight draws and grow the buffer.
    ///
    /// The returned offset is valid as a direct `data() + offset` write
    /// target. The caller is responsible for calling `flushBytesToGPU`
    /// and `commit()` after the writes are done.
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard, gnu::always_inline]] za::SizeT beginWrite(TBufferObject& obj, const za::SizeT byteCount)
    {
        if (m_writeCursor + byteCount > m_persistentBuffer.capacity()) [[unlikely]]
            handleOverflow(obj, byteCount);

        const auto result = m_writeCursor;
        m_writeCursor += byteCount;
        return result;
    }


    ////////////////////////////////////////////////////////////
    [[gnu::cold, gnu::noinline]] void handleOverflow(TBufferObject& obj, const za::SizeT byteCount)
    {
        // Waiting cannot make a monotonic cursor smaller. Grow exactly once.
        waitForSubmissions();
        growInternalStorage(obj, byteCount);
    }

    ////////////////////////////////////////////////////////////
    [[nodiscard]] za::SizeT writtenBytes() const
    {
        return m_writeCursor;
    }
    [[nodiscard]] za::SizeT committedBytes() const
    {
        return m_lastCommitCursor;
    }

    [[gnu::always_inline]] void commit()
    {
        if (m_writeCursor == 0u)
            return;

        const auto id      = priv::GlContext::getActiveThreadLocalGlContextId();
        m_lastCommitCursor = m_writeCursor;
        for (auto& submission : m_submissions)
        {
            if (submission.contextId == id)
            {
                submission.fence = priv::makeFence();
                return;
            }
        }
        m_submissions.emplaceBack(id, priv::makeFence());
    }


    ////////////////////////////////////////////////////////////
    /// \brief Opportunistically reclaim markers whose fences have signaled
    ///
    /// Polls the latest submission in each context with `priv::tryWaitOnFence` (non-blocking).
    /// Never resets the cursors: owners tracking offsets derived from the
    /// cursor (`PersistentGPUDrawableBatch`) must not observe spontaneous
    /// resets; only `drain()` rewinds to `0`.
    ///
    ////////////////////////////////////////////////////////////
    [[gnu::always_inline]] void reclaim()
    {
        for (za::SizeT i = m_submissions.size(); i != 0u; --i)
            if (priv::tryWaitOnFence(m_submissions[i - 1u].fence))
                m_submissions.erase(m_submissions.begin() + i - 1u);
    }


    ////////////////////////////////////////////////////////////
    /// \brief Block until every in-flight marker has signaled, then reset
    ///
    /// On return, the submission list is empty and both cursors are at `0`,
    /// regardless of whether uncommitted writes existed beforehand. Any
    /// uncommitted writes are intentionally discarded -- callers that
    /// want to keep them must `commit()` first.
    ///
    /// Use this when the caller requires the next `beginWrite` to start
    /// at offset `0` (e.g. `PersistentGPUDrawableBatch` after `clear()`,
    /// or the auto-batch path at frame start, where the enclosing
    /// framework already synchronized the GPU and the ring's per-commit
    /// fences were never created).
    ///
    ////////////////////////////////////////////////////////////
    [[gnu::always_inline]] void drain()
    {
        waitForSubmissions();
        m_writeCursor      = 0u;
        m_lastCommitCursor = 0u;
    }
};

} // namespace za
