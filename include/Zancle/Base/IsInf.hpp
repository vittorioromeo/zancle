#pragma once
// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/HasBuiltin.hpp"


#if ZA_HAS_BUILTIN(__builtin_isinf)

    ////////////////////////////////////////////////////////////
    #define ZA_ISINF __builtin_isinf

#else

    #include <cmath>

    ////////////////////////////////////////////////////////////
    #define ZA_ISINF ::std::isinf

#endif


////////////////////////////////////////////////////////////
/// \file
///
/// \brief Portable wrapper for `__builtin_isinf` / `std::isinf`
///
/// \warning Under `-ffinite-math-only` (implied by `-ffast-math`, which
///          the release presets use), the compiler assumes that no
///          infinity values exist and folds `ZA_ISINF(x)` to `false`.
///          Guard such checks with `#if !__FINITE_MATH_ONLY__`. A bit-pattern
///          test via `ZA_BIT_CAST` works in every build only if the bits first
///          pass through a `volatile`, as in `ToChars.hpp`: Clang folds it too.
///
////////////////////////////////////////////////////////////
