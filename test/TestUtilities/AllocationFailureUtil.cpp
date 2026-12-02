#include "AllocationFailureUtil.hpp"

#ifdef ALLOCATION_FAILURE_UTIL_AVAILABLE

    #include "Zancle/Base/SizeT.hpp"

    #include <stdlib.h>


namespace
{
////////////////////////////////////////////////////////////
// Per-thread state: trivial types, constant-initialized (usable from any allocation)
constinit thread_local bool      failureArmed    = false;
constinit thread_local bool      failureInjected = false;
constinit thread_local za::SizeT successesLeft   = 0u;


////////////////////////////////////////////////////////////
[[nodiscard]] void* allocate(const std::size_t size) noexcept
{
    if (failureArmed)
    {
        if (successesLeft == 0u)
        {
            failureArmed    = false;
            failureInjected = true;
            return nullptr;
        }

        --successesLeft;
    }

    return malloc(size > 0u ? size : 1u); // NOLINT(cppcoreguidelines-no-malloc, hicpp-no-malloc)
}


////////////////////////////////////////////////////////////
[[nodiscard]] void* allocateOrThrow(const std::size_t size)
{
    if (void* const ptr = allocate(size))
        return ptr;

    throw std::bad_alloc{};
}

} // namespace


////////////////////////////////////////////////////////////
void failAllocationAfter(const za::SizeT successes) noexcept
{
    failureArmed    = true;
    failureInjected = false;
    successesLeft   = successes;
}


////////////////////////////////////////////////////////////
bool stopFailingAllocations() noexcept
{
    failureArmed = false;
    return failureInjected;
}


////////////////////////////////////////////////////////////
// Replacements of every non-aligned form of the global allocation functions
////////////////////////////////////////////////////////////
void* operator new(const std::size_t size)
{
    return allocateOrThrow(size);
}

void* operator new[](const std::size_t size)
{
    return allocateOrThrow(size);
}

void* operator new(const std::size_t size, const std::nothrow_t&) noexcept
{
    return allocate(size);
}

void* operator new[](const std::size_t size, const std::nothrow_t&) noexcept
{
    return allocate(size);
}

void operator delete(void* const ptr) noexcept
{
    free(ptr); // NOLINT(cppcoreguidelines-no-malloc, hicpp-no-malloc)
}

void operator delete[](void* const ptr) noexcept
{
    free(ptr); // NOLINT(cppcoreguidelines-no-malloc, hicpp-no-malloc)
}

void operator delete(void* const ptr, std::size_t) noexcept
{
    free(ptr); // NOLINT(cppcoreguidelines-no-malloc, hicpp-no-malloc)
}

void operator delete[](void* const ptr, std::size_t) noexcept
{
    free(ptr); // NOLINT(cppcoreguidelines-no-malloc, hicpp-no-malloc)
}

void operator delete(void* const ptr, const std::nothrow_t&) noexcept
{
    free(ptr); // NOLINT(cppcoreguidelines-no-malloc, hicpp-no-malloc)
}

void operator delete[](void* const ptr, const std::nothrow_t&) noexcept
{
    free(ptr); // NOLINT(cppcoreguidelines-no-malloc, hicpp-no-malloc)
}

#endif
