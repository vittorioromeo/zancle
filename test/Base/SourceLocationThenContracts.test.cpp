// Zancle's `std::source_location` before `<contracts>`, which reads its private members (GCC 16, C++26)
#include "Zancle/Base/SourceLocation.hpp"

#ifdef __cpp_contracts
    #include <contracts>
#endif

// Other headers
#include "Tst/Tst.hpp"


TEST_CASE("[Base] Base/SourceLocation.hpp, then <contracts>")
{
    constexpr auto loc = za::SourceLocation::current();

    STATIC_CHECK(loc.line() > 0u);
}
