#include "StringifyZbStringUtil.hpp" // IWYU pragma: keep
#include "Tst/Tst.hpp"

#include "Zancle/String/String.hpp"

#include "Zancle/Container/InPlaceVector.hpp"
#include "Zancle/Container/SmallVector.hpp"
#include "Zancle/Container/Vector.hpp"

#include "Zancle/Base/InitializerList.hpp"
#include "Zancle/Base/SizeT.hpp"


namespace
{
namespace VectorInsertRangeTest // for unity builds
{
////////////////////////////////////////////////////////////
// Trivially copyable (not `int`, as `VectorCommon.test.cpp` already declares the names of those vectors)
using ShortVector        = za::Vector<short>;
using ShortSmallVector   = za::SmallVector<short, 4>;
using ShortInPlaceVector = za::InPlaceVector<short, 16>;

// Trivially relocatable, but not trivially copyable
using StringVector        = za::Vector<za::String>;
using StringSmallVector   = za::SmallVector<za::String, 4>;
using StringInPlaceVector = za::InPlaceVector<za::String, 16>;


////////////////////////////////////////////////////////////
// Not trivially relocatable, and owns memory, so that a leak or a double destruction is visible to sanitizers
struct Boxed
{
    static inline int live = 0;

    int* value;

    Boxed(const int v) : value{new int{v}}
    {
        ++live;
    }

    Boxed(const Boxed& rhs) : Boxed{*rhs.value}
    {
    }

    Boxed& operator=(const Boxed& rhs)
    {
        *value = *rhs.value;
        return *this;
    }

    ~Boxed()
    {
        delete value;
        --live;
    }

    [[nodiscard]] bool operator==(const int rhs) const
    {
        return *value == rhs;
    }
};

using BoxedVector        = za::Vector<Boxed>;
using BoxedSmallVector   = za::SmallVector<Boxed, 4>;
using BoxedInPlaceVector = za::InPlaceVector<Boxed, 16>;


////////////////////////////////////////////////////////////
template <typename TVector, typename T>
[[nodiscard]] bool elementsAre(const TVector& v, const std::initializer_list<T> expected)
{
    if (v.size() != expected.size())
        return false;

    za::SizeT i = 0u;
    for (const T& e : expected)
        if (!(v[i++] == e))
            return false;

    return true;
}

} // namespace VectorInsertRangeTest
} // namespace


ZA_TST_DECLARE_TYPE_NAME(VectorInsertRangeTest::ShortVector, "Vector<short>")
ZA_TST_DECLARE_TYPE_NAME(VectorInsertRangeTest::ShortSmallVector, "SmallVector<short, 4>")
ZA_TST_DECLARE_TYPE_NAME(VectorInsertRangeTest::ShortInPlaceVector, "InPlaceVector<short, 16>")
ZA_TST_DECLARE_TYPE_NAME(VectorInsertRangeTest::StringVector, "Vector<String>")
ZA_TST_DECLARE_TYPE_NAME(VectorInsertRangeTest::StringSmallVector, "SmallVector<String, 4>")
ZA_TST_DECLARE_TYPE_NAME(VectorInsertRangeTest::StringInPlaceVector, "InPlaceVector<String, 16>")
ZA_TST_DECLARE_TYPE_NAME(VectorInsertRangeTest::BoxedVector, "Vector<Boxed>")
ZA_TST_DECLARE_TYPE_NAME(VectorInsertRangeTest::BoxedSmallVector, "SmallVector<Boxed, 4>")
ZA_TST_DECLARE_TYPE_NAME(VectorInsertRangeTest::BoxedInPlaceVector, "InPlaceVector<Boxed, 16>")


////////////////////////////////////////////////////////////
TEMPLATE_TEST_CASE("[Base] Vector family: range insert and assign",
                   "",
                   VectorInsertRangeTest::ShortVector,
                   VectorInsertRangeTest::ShortSmallVector,
                   VectorInsertRangeTest::ShortInPlaceVector,
                   VectorInsertRangeTest::BoxedVector,
                   VectorInsertRangeTest::BoxedSmallVector,
                   VectorInsertRangeTest::BoxedInPlaceVector)
{
    using namespace VectorInsertRangeTest;

    using Item = typename TestType::value_type;

    Boxed::live = 0;

    SECTION("insert a range at the beginning, in the middle, and at the end")
    {
        TestType   vector{1, 2, 3};
        const Item extra[]{7, 8};

        Item* it = vector.insert(vector.begin() + 1, extra, extra + 2); // grows a `SmallVector` out of its inline storage
        CHECK(it == vector.begin() + 1);
        CHECK(elementsAre(vector, {1, 7, 8, 2, 3}));

        it = vector.insert(vector.begin(), {Item{0}});
        CHECK(it == vector.begin());
        CHECK(elementsAre(vector, {0, 1, 7, 8, 2, 3}));

        it = vector.insert(vector.end(), {Item{9}, Item{10}});
        CHECK(it == vector.end() - 2);
        CHECK(elementsAre(vector, {0, 1, 7, 8, 2, 3, 9, 10}));

        // Empty range
        it = vector.insert(vector.begin() + 2, extra, extra);
        CHECK(it == vector.begin() + 2);
        CHECK(vector.size() == 8u);
    }

    SECTION("insert into an empty vector")
    {
        TestType   vector;
        const Item extra[]{7, 8};

        Item* it = vector.insert(vector.begin(), extra, extra);
        CHECK(it == vector.begin());
        CHECK(vector.empty());

        it = vector.insert(vector.begin(), extra, extra + 2);
        CHECK(it == vector.begin());
        CHECK(elementsAre(vector, {7, 8}));
    }

    SECTION("insert up to the exact capacity")
    {
        TestType vector{1, 2, 3};
        vector.reserve(16u);

        while (vector.size() + 2u < vector.capacity())
            vector.pushBack(Item{4});

        const auto  capacity = vector.capacity();
        const Item  extra[]{7, 8};
        const Item* data = vector.data();

        vector.insert(vector.begin() + 1, extra, extra + 2);
        CHECK(vector.data() == data);
        CHECK(vector.size() == capacity);
        CHECK(vector[0] == 1);
        CHECK(vector[1] == 7);
        CHECK(vector[2] == 8);
        CHECK(vector[3] == 2);
        CHECK(vector.back() == 4);
    }

    SECTION("insert a subrange of the vector itself")
    {
        TestType withRoom{1, 2, 3, 4};
        withRoom.reserve(16u); // no growth
        withRoom.insert(withRoom.begin(), withRoom.begin() + 1, withRoom.begin() + 3);
        CHECK(elementsAre(withRoom, {2, 3, 1, 2, 3, 4}));

        // The subrange straddles `pos`
        withRoom.insert(withRoom.begin() + 2, withRoom.begin() + 1, withRoom.begin() + 4);
        CHECK(elementsAre(withRoom, {2, 3, 3, 1, 2, 1, 2, 3, 4}));

        TestType full{1, 2, 3, 4};
        full.shrinkToFit(); // growth (except for `InPlaceVector`): the source is moved while being copied
        full.insert(full.begin() + 2, full.begin(), full.end());
        CHECK(elementsAre(full, {1, 2, 1, 2, 3, 4, 3, 4}));
    }

    SECTION("assign")
    {
        TestType vector{1, 2, 3};

        vector.assign(5u, 9);
        CHECK(elementsAre(vector, {9, 9, 9, 9, 9}));

        vector[0] = 4;
        vector.assign(2u, vector[0]); // an element of the vector itself
        CHECK(elementsAre(vector, {4, 4}));

        vector.assign(7u, vector[1]); // the same, with more elements than before
        CHECK(elementsAre(vector, {4, 4, 4, 4, 4, 4, 4}));

        vector.assign(0u, 1);
        CHECK(vector.empty());
    }

    CHECK(Boxed::live == 0);
}


////////////////////////////////////////////////////////////
TEMPLATE_TEST_CASE("[Base] Vector family: range insert and assign of strings",
                   "",
                   VectorInsertRangeTest::StringVector,
                   VectorInsertRangeTest::StringSmallVector,
                   VectorInsertRangeTest::StringInPlaceVector)
{
    using VectorInsertRangeTest::elementsAre;

    const za::String extra[]{"a string long enough to be on the heap", "y"};

    SECTION("insert")
    {
        TestType vector{"a", "b"};

        vector.insert(vector.begin() + 1, extra, extra + 2);
        CHECK(elementsAre(vector, {za::String{"a"}, extra[0], extra[1], za::String{"b"}}));

        vector.insert(vector.begin(), {za::String{"first"}, za::String{"second"}});
        CHECK(vector.size() == 6u);
        CHECK(vector[0] == "first");
        CHECK(vector[1] == "second");
        CHECK(vector[5] == "b");
    }

    SECTION("insert without growth")
    {
        TestType vector{"a", "b"};
        vector.reserve(16u);

        vector.insert(vector.begin() + 1, extra, extra + 2);
        CHECK(elementsAre(vector, {za::String{"a"}, extra[0], extra[1], za::String{"b"}}));

        // A subrange of the vector itself that straddles `pos`
        vector.insert(vector.begin() + 2, vector.begin() + 1, vector.begin() + 3);
        CHECK(elementsAre(vector, {za::String{"a"}, extra[0], extra[0], extra[1], extra[1], za::String{"b"}}));
    }

    SECTION("assign")
    {
        TestType vector{"a string long enough to be on the heap"};

        vector.assign(5u, vector[0]);
        CHECK(vector.size() == 5u);
        CHECK(vector[4] == "a string long enough to be on the heap");
    }
}
