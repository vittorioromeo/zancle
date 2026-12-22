// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Graphics/RingPieSliceShapeData.hpp"

#include "Zancle/Graphics/Priv/ArcBounds.hpp"
#include "Zancle/Graphics/ShapeUtils.hpp"
#include "Zancle/Graphics/Transform.hpp"

#include "Zancle/Geometry/Rect2.hpp"
#include "Zancle/Geometry/Vec2.hpp"

#include "Zancle/Math/Ceil.hpp"
#include "Zancle/Math/Constants.hpp"
#include "Zancle/Math/Fabs.hpp"
#include "Zancle/Math/MinMax.hpp"
#include "Zancle/Math/MinMaxMacros.hpp"
#include "Zancle/Math/SinCosLookup.hpp"


namespace za
{
////////////////////////////////////////////////////////////
Rect2f RingPieSliceShapeData::getLocalBounds() const noexcept
{
    if (!hasVisibleGeometry()) [[unlikely]]
        return {};

    const float absSweep = ZA_MATH_FABSF(sweepAngle.asRadians());
    const float startRad = (sweepAngle.asRadians() < 0.f) ? startAngle.asRadians() + sweepAngle.asRadians()
                                                          : startAngle.asRadians();

    const auto idFn = [](const Vec2f p) noexcept { return p; };

    const auto outerAabb = priv::computeArcBounds(startRad,
                                                  absSweep,
                                                  /* includeHub */ false,
                                                  {},
                                                  [this](const float a) noexcept
    { return priv::ringArcPointAtAngle(outerRadius, outerRadius, a); },
                                                  idFn);

    const auto innerAabb = priv::computeArcBounds(startRad,
                                                  absSweep,
                                                  /* includeHub */ false,
                                                  {},
                                                  [this](const float a) noexcept
    { return priv::ringArcPointAtAngle(outerRadius, innerRadius, a); },
                                                  idFn);

    return priv::mergeAabb(outerAabb, innerAabb);
}


////////////////////////////////////////////////////////////
Rect2f RingPieSliceShapeData::getGlobalBounds() const noexcept
{
    if (!hasVisibleGeometry()) [[unlikely]]
        return {};

    const auto transform = Transform::fromPositionScaleOriginRotation(position, scale, origin, rotation);

    const float sweepRad = sweepAngle.asRadians();
    const float startRad = startAngle.asRadians();

    // Must match the arc tessellation of `DrawableBatchImpl::add(const RingPieSliceShapeData&)`:
    // `pointCount` is per full circle of sweep, and a full turn or more is drawn as a ring.
    const float absSweep = ZA_MATH_FABSF(sweepRad);
    const bool  fullTurn = absSweep >= za::tau;

    const float        pointsInSweep = static_cast<float>(pointCount) * (absSweep / za::tau);
    const unsigned int arcSamples    = za::max(3u,
                                               fullTurn ? pointCount - 1u
                                                        : static_cast<unsigned int>(ZA_MATH_CEILF(pointsInSweep)));

    const float arcStep = fullTurn ? za::tau / static_cast<float>(arcSamples)
                                   : ShapeUtils::computeArcAngleStep(sweepRad, arcSamples);

    // Outer arc, then the two ends of the inner one: the rest of the inner arc lies in the hull of these points
    return priv::computePolygonBounds(arcSamples + 2u,
                                      [&](const unsigned int i) noexcept
    {
        const bool         onOuterArc = i < arcSamples;
        const unsigned int local      = onOuterArc ? i : (i - arcSamples) * (arcSamples - 1u);
        const float        radius     = onOuterArc ? outerRadius : innerRadius;
        return priv::ringArcPointAtAngle(outerRadius, radius, startRad + static_cast<float>(local) * arcStep);
    },
                                      [&](const Vec2f p) noexcept { return transform.transformPoint(p); });
}


////////////////////////////////////////////////////////////
Vec2f RingPieSliceShapeData::getCentroid() const noexcept
{
    const Vec2f center{outerRadius, outerRadius};

    if (!hasVisibleGeometry()) [[unlikely]]
        return center;

    const float sweepRad = sweepAngle.asRadians();
    const float absSweep = ZA_MIN(ZA_MATH_FABSF(sweepRad), za::tau); // Larger sweeps are drawn as a full ring
    const float halfSwp  = absSweep * 0.5f;

    const auto [sinHalf, cosHalf] = za::sinCosLookup(halfSwp);

    const float d = priv::annulusSectorCentroidDistance(outerRadius, innerRadius, absSweep, sinHalf);

    if (d == 0.f) [[unlikely]]
        return center;

    // Bisector direction in the ring convention `(cos, sin)`, evaluated at startAngle + sweep/2.
    // (Works for negative sweep too: the bisector is always the angular midpoint of the sector.)
    const float bisector = startAngle.asRadians() + sweepRad * 0.5f;

    const auto [sinB, cosB] = za::sinCosLookup(bisector);

    return {center.x + d * cosB, center.y + d * sinB};
}

} // namespace za
