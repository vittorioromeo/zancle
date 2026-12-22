#pragma once
// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Dear ImGui user configuration for Zancle
//
// This header is injected into Dear ImGui via the
// `IMGUI_USER_CONFIG` compile definition (set by the
// `zancle-imgui` CMake target). It does four things:
//
//   1. Wires `IM_ASSERT` into Zancle's assertion macro.
//   2. Defines `IM_VEC2_CLASS_EXTRA` and `IM_VEC4_CLASS_EXTRA`
//      so that `ImVec2`/`ImVec4` interoperate seamlessly with
//      `za::Vec2<T>` and `za::Color`.
//   3. Enables Dear ImGui's `ImVec2`/`ImVec4` math operators by
//      defining `IMGUI_DEFINE_MATH_OPERATORS`.
//   4. Makes the vertex indices 32-bit by defining `ImDrawIdx`.
//
// User code does not need to include this file directly: it is
// pulled in transitively by `IncludeImGui.hpp` and
// `IncludeImGuiInternal.hpp`.
////////////////////////////////////////////////////////////


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Graphics/Color.hpp" // IWYU pragma: keep

#include "Zancle/Geometry/Priv/Vec2Base.hpp" // IWYU pragma: keep

#include "Zancle/Base/Assert.hpp"
#include "Zancle/Base/IntTypes.hpp" // IWYU pragma: keep


////////////////////////////////////////////////////////////
// Conversions between `ImVec2` and `za::Vec2<T>`
////////////////////////////////////////////////////////////
#define IM_VEC2_CLASS_EXTRA                                                        \
    template <typename T>                                                          \
    explicit ImVec2(const ::za::Vec2<T>& v)                                        \
    {                                                                              \
        x = static_cast<float>(v.x);                                               \
        y = static_cast<float>(v.y);                                               \
    }                                                                              \
                                                                                   \
    template <typename T>                                                          \
    [[gnu::always_inline, gnu::pure]] explicit operator ::za::Vec2<T>() const      \
    {                                                                              \
        return ::za::Vec2<T>(static_cast<T>(x), static_cast<T>(y));                \
    }                                                                              \
                                                                                   \
    [[gnu::always_inline, gnu::pure]] operator ::za::Vec2f() const                 \
    {                                                                              \
        return ::za::Vec2f(x, y);                                                  \
    }                                                                              \
                                                                                   \
    [[gnu::always_inline, gnu::pure]] ImVec2 operator+(const ::za::Vec2f& v) const \
    {                                                                              \
        return ImVec2(x + v.x, y + v.y);                                           \
    }                                                                              \
                                                                                   \
    [[gnu::always_inline, gnu::pure]] ImVec2 operator-(const ::za::Vec2f& v) const \
    {                                                                              \
        return ImVec2(x - v.x, y - v.y);                                           \
    }


////////////////////////////////////////////////////////////
// Conversions between `ImVec4` and `za::Color`
////////////////////////////////////////////////////////////
#define IM_VEC4_CLASS_EXTRA                                        \
    [[gnu::always_inline]] ImVec4(const ::za::Color& c) :          \
        x(c.r / 255.f),                                            \
        y(c.g / 255.f),                                            \
        z(c.b / 255.f),                                            \
        w(c.a / 255.f)                                             \
    {                                                              \
    }                                                              \
                                                                   \
    [[gnu::always_inline, gnu::pure]] operator ::za::Color() const \
    {                                                              \
        return ::za::Color::fromFloats(x, y, z, w);                \
    }


////////////////////////////////////////////////////////////
// Enable math operators (`+`, `-`, `*`, `/`) on `ImVec2` / `ImVec4`
////////////////////////////////////////////////////////////
#define IMGUI_DEFINE_MATH_OPERATORS


////////////////////////////////////////////////////////////
// With the default 16-bit indices, a window can only have 65535 vertices, as the
// renderer backend sticks to OpenGL ES 3.0, which cannot draw with vertex offsets
////////////////////////////////////////////////////////////
#define ImDrawIdx unsigned int


////////////////////////////////////////////////////////////
// Route Dear ImGui assertions through Zancle's assertion macro
////////////////////////////////////////////////////////////
#define IM_ASSERT ZA_ASSERT
