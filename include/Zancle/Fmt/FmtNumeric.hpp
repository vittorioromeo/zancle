#pragma once
// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////

#include "Zancle/Config.hpp"

#include "Zancle/Fmt/Fmt.hpp"
#include "Zancle/Fmt/FmtResult.hpp"

#include "Zancle/Trait/IsEnum.hpp"
#include "Zancle/Trait/IsFloatingPoint.hpp"
#include "Zancle/Trait/IsIntegral.hpp"
#include "Zancle/Trait/IsSame.hpp"
#include "Zancle/Trait/UnderlyingType.hpp"


namespace za::priv
{
////////////////////////////////////////////////////////////
/// \brief Arithmetic types with a `fmtArg` body in `FmtNumeric.cpp`.
////////////////////////////////////////////////////////////
template <typename T>
inline constexpr bool isFmtNumeric = ZA_IS_SAME(T, bool) || ZA_IS_SAME(T, char) || ZA_IS_SAME(T, signed char) ||
                                     ZA_IS_SAME(T, short) || ZA_IS_SAME(T, int) || ZA_IS_SAME(T, long) ||
                                     ZA_IS_SAME(T, long long) || ZA_IS_SAME(T, unsigned char) ||
                                     ZA_IS_SAME(T, unsigned short) || ZA_IS_SAME(T, unsigned int) ||
                                     ZA_IS_SAME(T, unsigned long) || ZA_IS_SAME(T, unsigned long long) ||
                                     ZA_IS_SAME(T, float) || ZA_IS_SAME(T, double) || ZA_IS_SAME(T, long double);

} // namespace za::priv


namespace za
{
////////////////////////////////////////////////////////////
template <typename T>
    requires(isIntegral<T> || isFloatingPoint<T>)
inline constexpr char fmtArgDefaultAlign<T> = '>';


////////////////////////////////////////////////////////////
// `bool` formats as the string `"true"` / `"false"`, so left-align by
// default (matching string-like types). Overrides the numeric '>' above.
////////////////////////////////////////////////////////////
template <>
inline constexpr char fmtArgDefaultAlign<bool> = '<';


////////////////////////////////////////////////////////////
// `char` formats as a glyph by default (matching `libfmt` / `std::format`),
// so left-align like other string-like types. Overrides the numeric '>' above.
// `signed char` / `unsigned char` keep numeric right-alignment.
////////////////////////////////////////////////////////////
template <>
inline constexpr char fmtArgDefaultAlign<char> = '<';


////////////////////////////////////////////////////////////
// Enums format as their underlying type (see the enum `fmtArg` below), so
// they align like it too.
////////////////////////////////////////////////////////////
template <typename T>
    requires isEnum<T>
inline constexpr char fmtArgDefaultAlign<T> = fmtArgDefaultAlign<UnderlyingType<T>>;


////////////////////////////////////////////////////////////
/// \brief Integer `fmtArg`. Body defined in `FmtNumeric.cpp`;
/// explicit instantiations cover every standard integer type.
////////////////////////////////////////////////////////////
template <typename T>
    requires(isIntegral<T> && priv::isFmtNumeric<T>)
[[nodiscard]] ZA_SYSTEM_API FmtResult fmtArg(FmtSink& sink, const T& arg, const FmtSpec& spec);


////////////////////////////////////////////////////////////
/// \brief `char` `fmtArg`: formats as a single-byte glyph by default and
/// on `:c`, and as the value of the byte (0 to 255, even if `char` is
/// signed) on `:d` / `:x` / `:X` / `:o` / `:b`. Matches `std::format`
/// semantics; `signed char` and `unsigned char` still go through the
/// integer template above.
////////////////////////////////////////////////////////////
[[nodiscard]] ZA_SYSTEM_API FmtResult fmtArg(FmtSink& sink, const char& arg, const FmtSpec& spec);


////////////////////////////////////////////////////////////
/// \brief Floating-point `fmtArg`. Body defined in `FmtNumeric.cpp`;
/// explicit instantiations cover every standard floating-point type.
////////////////////////////////////////////////////////////
template <typename T>
    requires(isFloatingPoint<T> && priv::isFmtNumeric<T>)
[[nodiscard]] ZA_SYSTEM_API FmtResult fmtArg(FmtSink& sink, const T& arg, const FmtSpec& spec);


////////////////////////////////////////////////////////////
/// \brief Other arithmetic types (`wchar_t`, `char8_t`, `char16_t`,
/// `char32_t`, `__int128`, extended floating-point types) are not
/// supported: deleted so that they fail to compile rather than to link.
/// Convert them to a supported type first.
////////////////////////////////////////////////////////////
template <typename T>
    requires((isIntegral<T> || isFloatingPoint<T>) && !priv::isFmtNumeric<T>)
FmtResult fmtArg(FmtSink& sink, const T& arg, const FmtSpec& spec) = delete;


////////////////////////////////////////////////////////////
// `extern template` declarations: tell consuming TUs not to implicitly
// instantiate -- the explicit instantiations in `FmtNumeric.cpp`
// provide the symbols. Keep this list in sync with `priv::isFmtNumeric`.
//
// `dispatchFmtArg<T>` and `dispatchFmtArgErased<T>` are also pre-instantiated
// here, since they always appear in lockstep with `fmtArg<T>` along the
// type-erased dispatch path. Both are called either through a function
// pointer (`dispatchFmtArgErased`) or directly by it (`dispatchFmtArg`), so
// the loss of inlining at consumer call sites is negligible.
//
// Both dispatchers are `constexpr` (thus inline), and `dllimport` is ignored on inline
// functions, so only their explicit instantiation definitions are marked `ZA_SYSTEM_API`.
////////////////////////////////////////////////////////////
#define ZA_FMT_EXTERN(T)                                                                                          \
    extern template ZA_SYSTEM_API FmtResult fmtArg<T>(FmtSink&, const T&, const FmtSpec&);                        \
    extern template FmtResult               priv::dispatchFmtArg<T>(FmtSink&, const T&, const FmtSpec&) noexcept; \
    extern template FmtResult priv::dispatchFmtArgErased<T>(FmtSink&, const void*, const FmtSpec&) noexcept

ZA_FMT_EXTERN(bool);

ZA_FMT_EXTERN(signed char);
ZA_FMT_EXTERN(short);
ZA_FMT_EXTERN(int);
ZA_FMT_EXTERN(long);
ZA_FMT_EXTERN(long long);

ZA_FMT_EXTERN(unsigned char);
ZA_FMT_EXTERN(unsigned short);
ZA_FMT_EXTERN(unsigned int);
ZA_FMT_EXTERN(unsigned long);
ZA_FMT_EXTERN(unsigned long long);

ZA_FMT_EXTERN(float);
ZA_FMT_EXTERN(double);
ZA_FMT_EXTERN(long double);

#undef ZA_FMT_EXTERN

// `char` has a non-template `fmtArg` (declared above), so only the
// dispatcher instantiations are pre-emitted here.
extern template FmtResult priv::dispatchFmtArg<char>(FmtSink&, const char&, const FmtSpec&) noexcept;
extern template FmtResult priv::dispatchFmtArgErased<char>(FmtSink&, const void*, const FmtSpec&) noexcept;


////////////////////////////////////////////////////////////
/// \brief Enum `fmtArg`: dispatches to the integral overload of the
/// underlying type. Inline because it does no real work beyond a cast.
////////////////////////////////////////////////////////////
template <typename T>
    requires isEnum<T>
[[nodiscard, gnu::always_inline]] inline FmtResult fmtArg(FmtSink& sink, const T& arg, const FmtSpec& spec)
{
    return fmtArg(sink, static_cast<UnderlyingType<T>>(arg), spec);
}

} // namespace za


////////////////////////////////////////////////////////////
/// \file
/// Opt-in extension: numeric `fmtArg` overloads (integers,
/// floats, enums).
///
/// Bodies live out-of-line in `FmtNumeric.cpp` and are explicitly
/// instantiated for every standard arithmetic type. The header therefore
/// does **not** pull in `<Zancle/String/ToChars.hpp>` (or its transitive
/// builtins / math / trait dependencies); call sites only see the
/// declarations + the lightweight `IsIntegral` / `IsFloatingPoint` /
/// `IsEnum` / `UnderlyingType` traits that the constraints need.
///
/// Transitively re-exported by `<Zancle/Fmt/FmtToString.hpp>` and
/// `<Zancle/Err/Err.hpp>`, so most callers get it for free.
////////////////////////////////////////////////////////////
