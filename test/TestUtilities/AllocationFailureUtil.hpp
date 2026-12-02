// Header for Zancle unit tests.
//
// Fault injection for the global (non-aligned) `operator new` (e.g.
// `za::String`'s heap buffers), to test what happens when an allocation
// throws. `AllocationFailureUtil.cpp` replaces every non-aligned form of the
// global `operator new`/`operator delete` of the test executables that link
// it, with `malloc`/`free` equivalents (nothing changes for allocations made
// while no failure is armed). See `AlignedAllocationUtil.hpp` for the
// aligned forms.
//
// Only available (`ALLOCATION_FAILURE_UTIL_AVAILABLE` defined) with C++
// exceptions enabled, and where the allocation functions can be replaced:
// not with libc++ on Windows, whose headers declare them `dllimport`.

#pragma once

#ifdef __cpp_exceptions
    #include <new> // `_LIBCPP_VERSION`

    #if !(defined(_WIN32) && defined(_LIBCPP_VERSION))
        #define ALLOCATION_FAILURE_UTIL_AVAILABLE
    #endif
#endif


#ifdef ALLOCATION_FAILURE_UTIL_AVAILABLE

    #include "Zancle/Base/SizeT.hpp"


////////////////////////////////////////////////////////////
// On the calling thread: let the next `successes` non-aligned allocations
// succeed, then make the following one throw `std::bad_alloc` (once)
////////////////////////////////////////////////////////////
void failAllocationAfter(za::SizeT successes) noexcept;


////////////////////////////////////////////////////////////
// On the calling thread: cancel a pending `failAllocationAfter`
//
// Returns `true` if the failure was injected since it was requested.
////////////////////////////////////////////////////////////
[[nodiscard]] bool stopFailingAllocations() noexcept;

#endif
