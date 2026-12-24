#pragma once
// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Geometry/Angle.hpp"
#include "Zancle/Geometry/Priv/Vec2Base.hpp"

#include "Zancle/Math/Atan2.hpp"
#include "Zancle/Math/Cos.hpp"
#include "Zancle/Math/Floor.hpp"
#include "Zancle/Math/Sin.hpp"
#include "Zancle/Math/Sqrt.hpp"

#include "Zancle/Base/AssertAndAssume.hpp"
#include "Zancle/Base/IsInf.hpp"

#include "Zancle/Trait/IsFloatingPoint.hpp"


namespace za
{
////////////////////////////////////////////////////////////
template <typename T>
constexpr Vec2<T> Vec2<T>::fromAngle(const T r, const Angle phi)
{
    static_assert(ZA_IS_FLOATING_POINT(T));

    return {r * static_cast<T>(za::cos(phi.asRadians())), r * static_cast<T>(za::sin(phi.asRadians()))};
}


////////////////////////////////////////////////////////////
template <typename T>
constexpr T Vec2<T>::length() const
{
    static_assert(ZA_IS_FLOATING_POINT(T));

    // don't use `std::hypot` because of slow performance
    return za::sqrt(x * x + y * y);
}


////////////////////////////////////////////////////////////
template <typename T>
constexpr Vec2<T> Vec2<T>::normalized() const
{
    static_assert(ZA_IS_FLOATING_POINT(T));

    // Checks the actual divisor: non-zero components can still underflow (e.g. `{1e-30f, 0}`)
    // or overflow (e.g. `{1e20f, 1e20f}`) when computing the length
    const T len = length();
    ZA_ASSERT_AND_ASSUME(len > T{0} && !ZA_ISINF(len) && "Vec2::normalized() requires a non-zero, finite length");

    const T invLen = T{1} / len;

    return {x * invLen, y * invLen};
}


////////////////////////////////////////////////////////////
template <typename T>
constexpr Angle Vec2<T>::angleTo(const Vec2 rhs) const
{
    static_assert(ZA_IS_FLOATING_POINT(T));

    ZA_ASSERT_AND_ASSUME((x != T{0} || y != T{0}) && "cannot calculate angle to a zero vec2");
    ZA_ASSERT_AND_ASSUME((rhs.x != T{0} || rhs.y != T{0}) && "cannot calculate angle to a zero vec2");

    return radians(static_cast<float>(za::atan2(cross(rhs), dot(rhs))));
}


////////////////////////////////////////////////////////////
template <typename T>
constexpr Angle Vec2<T>::angle() const
{
    static_assert(ZA_IS_FLOATING_POINT(T));

    ZA_ASSERT_AND_ASSUME((x != T{0} || y != T{0}) && "cannot calculate angle from a zero vec2");

    return radians(static_cast<float>(za::atan2(y, x)));
}


////////////////////////////////////////////////////////////
template <typename T>
constexpr Vec2<T> Vec2<T>::rotatedBy(const Angle phi) const
{
    static_assert(ZA_IS_FLOATING_POINT(T));

    // No zero vec2 assert, because rotating a zero vec2 is well-defined (yields always itself)
    const T cos = za::cos(static_cast<T>(phi.asRadians()));
    const T sin = za::sin(static_cast<T>(phi.asRadians()));

    // Don't manipulate x and y separately, otherwise they're overwritten too early
    return Vec2<T>(cos * x - sin * y, sin * x + cos * y);
}


////////////////////////////////////////////////////////////
template <typename T>
constexpr Vec2<T> Vec2<T>::movedTowards(const T r, const Angle phi) const
{
    static_assert(ZA_IS_FLOATING_POINT(T));

    return *this + Vec2<T>::fromAngle(r, phi);
}


////////////////////////////////////////////////////////////
template <typename T>
constexpr Vec2<T> Vec2<T>::projectedOnto(const Vec2 axis) const
{
    static_assert(ZA_IS_FLOATING_POINT(T));

    // Checks the actual divisor: non-zero components can still underflow or overflow when squared
    const T axisLengthSquared = axis.lengthSquared();
    ZA_ASSERT_AND_ASSUME(axisLengthSquared > T{0} && !ZA_ISINF(axisLengthSquared) &&
                         "Vec2::projectedOnto() requires an axis with non-zero, finite length");

    return dot(axis) / axisLengthSquared * axis;
}


////////////////////////////////////////////////////////////
template <typename T>
constexpr Vec2<T> Vec2<T>::clampMaxLength(const T maxLength) const
{
    static_assert(ZA_IS_FLOATING_POINT(T));

    ZA_ASSERT_AND_ASSUME(maxLength >= T{0} && "non-negative maxLength required");

    const T currentLengthSquared = lengthSquared();

    if (currentLengthSquared <= maxLength * maxLength)
        return *this;

    return *this * (maxLength / za::sqrt(currentLengthSquared));
}


////////////////////////////////////////////////////////////
template <typename T>
constexpr Vec2<T> Vec2<T>::clampMaxLengthSquared(const T maxLengthSquared) const
{
    static_assert(ZA_IS_FLOATING_POINT(T));

    ZA_ASSERT_AND_ASSUME(maxLengthSquared >= T{0} && "non-negative maxLengthSquared required");

    const T currentLengthSquared = lengthSquared();

    if (currentLengthSquared <= maxLengthSquared)
        return *this;

    return *this * za::sqrt(maxLengthSquared / currentLengthSquared);
}


////////////////////////////////////////////////////////////
template <typename T>
constexpr Vec2<T> Vec2<T>::clampMinLength(const T minLength) const
{
    static_assert(ZA_IS_FLOATING_POINT(T));

    ZA_ASSERT_AND_ASSUME(minLength >= T{0} && "non-negative minLength required");

    const T currentLengthSquared = lengthSquared();

    ZA_ASSERT_AND_ASSUME(
        (currentLengthSquared != T{0} || minLength == T{0}) && "cannot clamp zero vec2 to a positive minimum length");

    if (currentLengthSquared >= minLength * minLength)
        return *this;

    return *this * (minLength / za::sqrt(currentLengthSquared));
}


////////////////////////////////////////////////////////////
template <typename T>
constexpr Vec2<T> Vec2<T>::clampMinLengthSquared(const T minLengthSquared) const
{
    static_assert(ZA_IS_FLOATING_POINT(T));

    ZA_ASSERT_AND_ASSUME(minLengthSquared >= T{0} && "non-negative minLengthSquared required");

    const T currentLengthSquared = lengthSquared();

    ZA_ASSERT_AND_ASSUME((currentLengthSquared != T{0} || minLengthSquared == T{0}) &&
                         "cannot clamp zero vec2 to a positive minimum squared length");

    if (currentLengthSquared >= minLengthSquared)
        return *this;

    return *this * za::sqrt(minLengthSquared / currentLengthSquared);
}


////////////////////////////////////////////////////////////
template <typename T>
constexpr Vec2<T> Vec2<T>::clampLength(const T minLength, const T maxLength) const
{
    static_assert(ZA_IS_FLOATING_POINT(T));

    ZA_ASSERT_AND_ASSUME(minLength >= T{0} && minLength <= maxLength && "0 <= minLength <= maxLength required");

    const T currentLengthSquared = lengthSquared();

    ZA_ASSERT_AND_ASSUME(
        (currentLengthSquared != T{0} || minLength == T{0}) && "cannot clamp zero vec2 to a positive minimum length");

    const T minLengthSquared = minLength * minLength;
    const T maxLengthSquared = maxLength * maxLength;

    // A zero vec2 is always in range here: either `minLength == 0`, or the precondition was violated
    if (currentLengthSquared >= minLengthSquared && currentLengthSquared <= maxLengthSquared)
        return *this;

    const T currentLength = za::sqrt(currentLengthSquared);

    // Compares the squares like the range check above: `currentLength` can round to exactly `minLength`
    if (currentLengthSquared < minLengthSquared)
        return *this * (minLength / currentLength);

    // Must be currentLength > maxLength
    return *this * (maxLength / currentLength);
}


////////////////////////////////////////////////////////////
template <typename T>
constexpr Vec2<T> Vec2<T>::clampLengthSquared(const T minLengthSquared, const T maxLengthSquared) const
{
    static_assert(ZA_IS_FLOATING_POINT(T));

    ZA_ASSERT_AND_ASSUME(minLengthSquared >= T{0} && minLengthSquared <= maxLengthSquared &&
                         "0 <= minLengthSquared <= maxLengthSquared required");

    const T currentLengthSquared = lengthSquared();

    ZA_ASSERT_AND_ASSUME((currentLengthSquared != T{0} || minLengthSquared == T{0}) &&
                         "cannot clamp zero vec2 to a positive minimum squared length");

    // A zero vec2 is always in range here: either `minLengthSquared == 0`, or the precondition was violated
    if (currentLengthSquared >= minLengthSquared && currentLengthSquared <= maxLengthSquared)
        return *this;

    if (currentLengthSquared < minLengthSquared)
        return *this * za::sqrt(minLengthSquared / currentLengthSquared);

    // Must be currentLengthSquared > maxLengthSquared
    return *this * za::sqrt(maxLengthSquared / currentLengthSquared);
}


////////////////////////////////////////////////////////////
template <typename T>
constexpr Vec2<T> Vec2<T>::componentWiseFloor() const
{
    static_assert(ZA_IS_FLOATING_POINT(T));

    return {za::floor(x), za::floor(y)};
}

} // namespace za
