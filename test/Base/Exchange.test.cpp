#include "Tst/Tst.hpp"

#include "Zancle/Base/Exchange.hpp"


TEST_CASE("[Base] Base/Exchange.hpp")
{
    SECTION("Exchange")
    {
        int a = 0;
        int b = 1;

        CHECK(za::exchange(a, b) == 0);
        CHECK(a == 1);
    }

    SECTION("noexcept")
    {
        struct ThrowingAssignment
        {
            ThrowingAssignment& operator=(int) // not `noexcept`
            {
                return *this;
            }
        };

        int                a = 0;
        ThrowingAssignment t;

        STATIC_CHECK(noexcept(za::exchange(a, 1)));
        STATIC_CHECK(!noexcept(za::exchange(t, 1)));
    }
}
