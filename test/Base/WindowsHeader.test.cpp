#include "Zancle/Config.hpp"

#ifdef ZA_SYSTEM_WINDOWS

// clang-format off
    #include "Zancle/Base/WindowsHeader.hpp"

    #if defined(__MINGW32__) && defined(__x86_64__)
        #include <x86intrin.h> // must still work after `WindowsHeader.hpp`, which keeps `<windows.h>` from including it
    #endif
// clang-format on

    #include "Tst/Tst.hpp"


TEST_CASE("[Base] Base/WindowsHeader.hpp")
{
    // Provided by `<emmintrin.h>` with MinGW
    YieldProcessor();
    MemoryBarrier();

    CHECK(GetCurrentProcessId() != 0u);

    #if defined(__MINGW32__) && defined(__x86_64__)
    CHECK(__bswapd(0x01'02'03'04) == 0x04'03'02'01);
    #endif
}

#endif
