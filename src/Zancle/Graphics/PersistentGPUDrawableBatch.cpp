// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/GLUtils/GLBufferObject.hpp"
#include "Zancle/GLUtils/GLPersistentRingBuffer.hpp"

#include "Zancle/Graphics/DrawableBatch.hpp"
#include "Zancle/Graphics/GLVAOGroup.hpp"
#include "Zancle/Graphics/IndexType.hpp"
#include "Zancle/Graphics/Vertex.hpp"

#include "Zancle/Container/Array.hpp"

#include "Zancle/Math/MinMax.hpp"

#include "Zancle/Base/Assert.hpp"
#include "Zancle/Base/Macros.hpp"
#include "Zancle/Base/Memcpy.hpp"
#include "Zancle/Base/SizeT.hpp"


namespace za::priv
{
namespace
{
////////////////////////////////////////////////////////////
struct FrameState
{
    GLVAOGroup persistentVaoGroup; //!< VAO, VBO, and EBO for this frame state

    mutable GLPersistentRingBuffer<GLVertexBufferObject>  vboRingBuffer; //!< Vertex ring buffer
    mutable GLPersistentRingBuffer<GLElementBufferObject> eboRingBuffer; //!< Index ring buffer

    FrameState() = default;

    ~FrameState()
    {
        eboRingBuffer.destroy(persistentVaoGroup.ebo);
        vboRingBuffer.destroy(persistentVaoGroup.vbo);
    }

    FrameState(const FrameState&)            = delete;
    FrameState& operator=(const FrameState&) = delete;

    FrameState(FrameState&&) noexcept = default;

    FrameState& operator=(FrameState&& rhs) noexcept
    {
        if (this == &rhs)
            return *this;

        // Must unmap the buffers before moving them
        vboRingBuffer.destroy(persistentVaoGroup.vbo);
        eboRingBuffer.destroy(persistentVaoGroup.ebo);

        persistentVaoGroup = ZA_MOVE(rhs.persistentVaoGroup);
        vboRingBuffer      = ZA_MOVE(rhs.vboRingBuffer);
        eboRingBuffer      = ZA_MOVE(rhs.eboRingBuffer);

        return *this;
    }
};

} // namespace


////////////////////////////////////////////////////////////
struct PersistentGPUStorage::Impl
{
    za::Array<FrameState, 3> frameStates;
    za::SizeT                currentFrameIndex{0u};


    ////////////////////////////////////////////////////////////
    [[nodiscard, gnu::always_inline, gnu::flatten]] FrameState& current() noexcept
    {
        return frameStates[currentFrameIndex];
    }


    ////////////////////////////////////////////////////////////
    [[nodiscard, gnu::always_inline, gnu::flatten]] const FrameState& current() const noexcept
    {
        return frameStates[currentFrameIndex];
    }


    ////////////////////////////////////////////////////////////
    [[gnu::always_inline]] void advance() noexcept
    {
        currentFrameIndex = (currentFrameIndex + 1u) % frameStates.size();
    }
};


////////////////////////////////////////////////////////////
PersistentGPUStorage::PersistentGPUStorage()                                           = default;
PersistentGPUStorage::~PersistentGPUStorage()                                          = default;
PersistentGPUStorage::PersistentGPUStorage(PersistentGPUStorage&&) noexcept            = default;
PersistentGPUStorage& PersistentGPUStorage::operator=(PersistentGPUStorage&&) noexcept = default;


////////////////////////////////////////////////////////////
void PersistentGPUStorage::clear()
{
    // Record the previous frame state's buffer capacities so
    // the next state can be pre-sized, avoiding incremental
    // growth on its first use.
    const auto prevVboCap = impl->current().vboRingBuffer.capacity();
    const auto prevEboCap = impl->current().eboRingBuffer.capacity();

    // Rotate to the next frame state. With N states, the state
    // we rotate into was last used N-1 frames ago, so its fence
    // is almost certainly signaled.
    impl->advance();

    auto& fs = impl->current();

    // Non-blocking reclaim: if the fence is already signaled,
    // the marker is removed here and `drain()` below becomes a
    // pure C++ no-op (no GL calls), avoiding the variable
    // latency of `glClientWaitSync` in the common path.
    fs.vboRingBuffer.reclaim();
    fs.eboRingBuffer.reclaim();
    fs.vboRingBuffer.drain();
    fs.eboRingBuffer.drain();

    // Pre-size if the new state's buffers are smaller than what
    // the previous frame needed. This turns ~20 incremental
    // reallocations into a single up-front allocation. Each
    // `reserveCapacity` may replace the underlying buffer object,
    // so we bump `attribStateGen` to invalidate any cached
    // VAO-attribute-pointer snapshots.
    if (prevVboCap > fs.vboRingBuffer.capacity())
    {
        const auto prevVboId = fs.persistentVaoGroup.vbo.getId();

        fs.vboRingBuffer.reserveCapacity(fs.persistentVaoGroup.vbo, prevVboCap);

        if (fs.persistentVaoGroup.vbo.getId() != prevVboId)
            ++fs.persistentVaoGroup.attribStateGen;
    }

    if (prevEboCap > fs.eboRingBuffer.capacity())
    {
        const auto prevEboId = fs.persistentVaoGroup.ebo.getId();

        fs.eboRingBuffer.reserveCapacity(fs.persistentVaoGroup.ebo, prevEboCap);

        if (fs.persistentVaoGroup.ebo.getId() != prevEboId)
            ++fs.persistentVaoGroup.attribStateGen;
    }

}


////////////////////////////////////////////////////////////
namespace
{
// Keep the submitted prefix immutable across repeated draws. Unsubmitted
// ranges may still change until commit, including after an explicit flush.
template <typename T, typename Buffer>
void upload(GLVAOGroup&                     group,
            GLPersistentRingBuffer<Buffer>& ring,
            Buffer&                         buffer,
            const T*                        data,
            const za::SizeT                 count,
            const za::SizeT                 offset)
{
    const auto end   = (offset + count) * sizeof(T);
    const auto begin = za::max(offset * sizeof(T), ring.committedBytes());
    if (begin >= end)
        return;

    if (end > ring.writtenBytes())
    {
        const auto id = buffer.getId();
        (void)ring.beginWrite(buffer, end - ring.writtenBytes());
        if (buffer.getId() != id)
            ++group.attribStateGen;
    }

    ZA_MEMCPY(static_cast<unsigned char*>(ring.data()) + begin,
              reinterpret_cast<const unsigned char*>(data) + begin,
              end - begin);
    ring.flushBytesToGPU(buffer, begin, end - begin);
}
} // namespace


////////////////////////////////////////////////////////////
void PersistentGPUStorage::uploadVertices(const Vertex* vertices, const za::SizeT count, const za::SizeT offset)
{
    auto& fs = impl->current();
    upload(fs.persistentVaoGroup, fs.vboRingBuffer, fs.persistentVaoGroup.vbo, vertices, count, offset);
}


////////////////////////////////////////////////////////////
void PersistentGPUStorage::uploadIndices(const IndexType* indices, const za::SizeT count, const za::SizeT offset)
{
    auto& fs = impl->current();
    upload(fs.persistentVaoGroup, fs.eboRingBuffer, fs.persistentVaoGroup.ebo, indices, count, offset);
}


////////////////////////////////////////////////////////////
void PersistentGPUStorage::reserveVertexCapacity(const za::SizeT count)
{
    for (auto& fs : impl->frameStates)
    {
        const auto prevVboId = fs.persistentVaoGroup.vbo.getId();

        fs.vboRingBuffer.reserveCapacity(fs.persistentVaoGroup.vbo, sizeof(Vertex) * count);

        if (fs.persistentVaoGroup.vbo.getId() != prevVboId)
            ++fs.persistentVaoGroup.attribStateGen;
    }
}


////////////////////////////////////////////////////////////
void PersistentGPUStorage::reserveIndexCapacity(const za::SizeT count)
{
    for (auto& fs : impl->frameStates)
    {
        const auto prevEboId = fs.persistentVaoGroup.ebo.getId();

        fs.eboRingBuffer.reserveCapacity(fs.persistentVaoGroup.ebo, sizeof(IndexType) * count);

        if (fs.persistentVaoGroup.ebo.getId() != prevEboId)
            ++fs.persistentVaoGroup.attribStateGen;
    }
}


////////////////////////////////////////////////////////////
[[nodiscard]] const GLVAOGroup& PersistentGPUStorage::getVAOGroup() const
{
    return impl->current().persistentVaoGroup;
}


////////////////////////////////////////////////////////////
void PersistentGPUStorage::commitPendingDrawSubmission() const
{
    const auto& fs = impl->current();
    fs.vboRingBuffer.commit();
    fs.eboRingBuffer.commit();
}

} // namespace za::priv
