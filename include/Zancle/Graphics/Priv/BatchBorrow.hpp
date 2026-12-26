#pragma once
// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md

#include "Zancle/Config.hpp"

#ifdef ZA_DEBUG
    #include "Zancle/Concurrency/Atomic.hpp"

    #include "Zancle/Base/Assert.hpp"

namespace za::priv
{
////////////////////////////////////////////////////////////
/// Debug-only count of pending batches. Track each resource once per
/// target submission, independent of the number of draws in the batch.
class BatchResource
{
    friend class BatchBorrow;
    mutable Atomic<unsigned int> m_borrows{0u};

public:
    BatchResource() = default;
    BatchResource(BatchResource&& other) noexcept
    {
        other.checkIdle();
    }
    ~BatchResource()
    {
        checkIdle();
    }

    void checkIdle() const
    {
        ZA_ASSERT(m_borrows.loadRelaxed() == 0u && "Flush pending batches before moving or destroying a draw resource");
    }
};

class BatchBorrow
{
    const BatchResource* m_resource{};

public:
    BatchBorrow() = default;
    ~BatchBorrow()
    {
        reset();
    }
    BatchBorrow(BatchBorrow&& other) noexcept : m_resource(other.m_resource)
    {
        other.m_resource = nullptr;
    }
    BatchBorrow& operator=(BatchBorrow&& other) noexcept
    {
        if (this != &other)
        {
            reset();
            m_resource       = other.m_resource;
            other.m_resource = nullptr;
        }
        return *this;
    }

    void reset(const BatchResource* next = nullptr)
    {
        if (m_resource)
            m_resource->m_borrows.fetchSubRelaxed(1u);
        m_resource = next;
        if (next)
            next->m_borrows.fetchAddRelaxed(1u);
    }
};
} // namespace za::priv
#endif
