#include "Tst/Tst.hpp"

#include "Zancle/Base/BitCast.hpp"
#include "Zancle/Base/IntTypes.hpp"
#include "Zancle/Base/IsFiniteBits.hpp"
#include "Zancle/Base/Strchr.hpp"
#include "Zancle/Base/Strcpy.hpp"
#include "Zancle/Base/Strcspn.hpp"
#include "Zancle/Base/Strdup.hpp"
#include "Zancle/Base/Stricmp.hpp"
#include "Zancle/Base/Strncmp.hpp"
#include "Zancle/Base/Strncpy.hpp"
#include "Zancle/Base/Strnlen.hpp"
#include "Zancle/Base/Strpbrk.hpp"
#include "Zancle/Base/Strrchr.hpp"
#include "Zancle/Base/Strspn.hpp"
#include "Zancle/Base/Wcsncmp.hpp"

#include <cstdlib>


namespace
{
////////////////////////////////////////////////////////////
// `volatile` so that the checks are not constant-folded, exercising the run-time path
template <typename T>
[[nodiscard]] T opaque(const T value)
{
    volatile T v = value;
    return v;
}

} // namespace


TEST_CASE("[Base] C string wrappers")
{
    SECTION("Search")
    {
        const char* const s = "a,b;c,d";

        CHECK(ZA_STRCHR(s, ',') == s + 1);
        CHECK(ZA_STRRCHR(s, ',') == s + 5);
        CHECK(ZA_STRPBRK(s, ";d") == s + 3);
        CHECK(ZA_STRCSPN(s, ";") == 3u);
        CHECK(ZA_STRSPN("aab", "a") == 2u);
    }

    SECTION("Compare")
    {
        CHECK(ZA_STRNCMP("abcX", "abcY", 3) == 0);
        CHECK(ZA_STRNCMP("abcX", "abcY", 4) < 0);
        CHECK(ZA_WCSNCMP(L"abcX", L"abcY", 3) == 0);
        CHECK(ZA_WCSNCMP(L"abcY", L"abcX", 4) > 0);
    }

    SECTION("Copy")
    {
        char buffer[4]{'x', 'x', 'x', 'x'};

        CHECK(ZA_STRCPY(buffer, "ab") == buffer);
        CHECK(ZA_STRNCMP(buffer, "ab", 3) == 0);

        CHECK(ZA_STRNCPY(buffer, "c", 3) == buffer); // pads with terminators up to the count
        CHECK(ZA_STRNCMP(buffer, "c", 3) == 0);
        CHECK(buffer[2] == '\0');
        CHECK(buffer[3] == 'x');

        char* const copy = ZA_STRDUP("hello");
        REQUIRE(copy != nullptr);
        CHECK(ZA_STRNCMP(copy, "hello", 6) == 0);
        std::free(copy);
    }

    SECTION("ZA_STRNLEN")
    {
        const char unterminated[4]{'a', 'b', 'c', 'd'};

        CHECK(ZA_STRNLEN(unterminated, 4) == 4u);
        CHECK(ZA_STRNLEN(unterminated, 2) == 2u);
        CHECK(ZA_STRNLEN("ab", 4) == 2u);
    }
}


TEST_CASE("[Base] ZA_STRICMP, ZA_STRNICMP")
{
    STATIC_CHECK(ZA_STRICMP("AbC", "aBc") == 0);
    STATIC_CHECK(ZA_STRICMP("abc", "ABD") < 0);
    STATIC_CHECK(ZA_STRICMP("abd", "ABC") > 0);
    STATIC_CHECK(ZA_STRICMP("ab", "ABC") < 0);
    STATIC_CHECK(ZA_STRNICMP("HELLO world", "hello there", 5) == 0);
    STATIC_CHECK(ZA_STRNICMP("HELLO world", "hello there", 7) > 0);

    const char upper[]{"MIXED_Case1"};
    CHECK(ZA_STRICMP(upper, "mixed_cASE1") == 0);
    CHECK(ZA_STRICMP(upper, "mixed-case1") > 0); // only letters fold: '_' (0x5F) > '-' (0x2D)
}


TEST_CASE("[Base] ZA_ISFINITE_BITS")
{
    // Built from bits, without `<limits>`, so that `-ffast-math` builds do not warn
    constexpr float  infFloat     = ZA_BIT_CAST(float, za::U32{0x7F'80'00'00u});
    constexpr float  negInfFloat  = ZA_BIT_CAST(float, za::U32{0xFF'80'00'00u});
    constexpr float  nanFloat     = ZA_BIT_CAST(float, za::U32{0x7F'C0'00'00u});
    constexpr float  maxFloat     = ZA_BIT_CAST(float, za::U32{0x7F'7F'FF'FFu});
    constexpr double infDouble    = ZA_BIT_CAST(double, za::U64{0x7F'F0'00'00'00'00'00'00ull});
    constexpr double negInfDouble = ZA_BIT_CAST(double, za::U64{0xFF'F0'00'00'00'00'00'00ull});
    constexpr double nanDouble    = ZA_BIT_CAST(double, za::U64{0x7F'F8'00'00'00'00'00'00ull});
    constexpr double maxDouble    = ZA_BIT_CAST(double, za::U64{0x7F'EF'FF'FF'FF'FF'FF'FFull});

    STATIC_CHECK(ZA_ISFINITE_BITS(maxFloat) && !ZA_ISFINITE_BITS(infFloat) && !ZA_ISFINITE_BITS(nanFloat));
    STATIC_CHECK(ZA_ISFINITE_BITS(maxDouble) && !ZA_ISFINITE_BITS(infDouble) && !ZA_ISFINITE_BITS(nanDouble));

    // At run time too, also with `-ffinite-math-only`, where Clang could otherwise fold the test to `true`
    CHECK(ZA_ISFINITE_BITS(opaque(0.f)));
    CHECK(ZA_ISFINITE_BITS(opaque(maxFloat)));
    CHECK(!ZA_ISFINITE_BITS(opaque(infFloat)));
    CHECK(!ZA_ISFINITE_BITS(opaque(negInfFloat)));
    CHECK(!ZA_ISFINITE_BITS(opaque(nanFloat)));

    CHECK(ZA_ISFINITE_BITS(opaque(-2.5)));
    CHECK(ZA_ISFINITE_BITS(opaque(maxDouble)));
    CHECK(!ZA_ISFINITE_BITS(opaque(infDouble)));
    CHECK(!ZA_ISFINITE_BITS(opaque(negInfDouble)));
    CHECK(!ZA_ISFINITE_BITS(opaque(nanDouble)));
}
