#pragma once
// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Scn/ScnCore.hpp"

#include "Zancle/String/FromChars.hpp"
#include "Zancle/String/FromCharsRadix.hpp"
#include "Zancle/String/ToCharsRadix.hpp" // `priv::radixDigitBits`

#include "Zancle/Vocabulary/Radix.hpp"

#include "Zancle/Base/Assert.hpp"
#include "Zancle/Base/SizeT.hpp"

#include "Zancle/Trait/IsFloatingPoint.hpp"
#include "Zancle/Trait/IsIntegral.hpp"
#include "Zancle/Trait/IsSame.hpp"
#include "Zancle/Trait/IsUnsigned.hpp"
#include "Zancle/Trait/MakeUnsigned.hpp"


namespace za
{
////////////////////////////////////////////////////////////
/// \brief `scnArg` for any standard integral type (excluding `bool`).
///
/// Skips leading whitespace, then reads an optional `+` / `-` sign
/// (rejected for unsigned destinations) followed by decimal digits.
/// Stops at the first non-digit byte (which is *not* consumed).
///
/// Returns `false` on EOF / no-digits / overflow, with no length limit.
/// On a contiguous source, this is `fromChars` on `remaining()`: a failed
/// parse consumes nothing, or the whole digit run on overflow. Elsewhere,
/// a failed parse may also have consumed a sign and digits.
///
////////////////////////////////////////////////////////////
template <typename T, ScnSource S>
    requires(isIntegral<T> && !ZA_IS_SAME(T, bool))
[[nodiscard]] bool scnArg(S& src, T& out)
{
    scnSkipWhitespace(src);

    if constexpr (ContiguousScnSource<S>)
    {
        const StringView rem = src.remaining();
        const auto       r   = fromChars(rem.data(), rem.data() + rem.size(), out);

        src.advance(static_cast<SizeT>(r.ptr - rem.data()));
        return r.ec == FromCharsError::None;
    }
    else
    {
        auto c = src.peek();
        if (!c)
            return false;

        bool isNegative = false;
        if (*c == '+' || *c == '-')
        {
            isNegative = *c == '-';
            src.consume();
            c = src.peek();
        }

        using UnsignedT = MakeUnsigned<T>;

        UnsignedT result   = 0;
        bool      gotAny   = false;
        bool      overflow = false;

        constexpr auto maxPositive = static_cast<UnsignedT>(priv::maxIntegral<T>());

        const auto limit = [&]
        {
            if constexpr (isUnsigned<T>)
                return maxPositive;
            else
                return isNegative ? static_cast<UnsignedT>(maxPositive + 1u) : maxPositive;
        }();

        // Hoisted out of the loop, as in `fromChars`
        const auto limitDiv10 = static_cast<UnsignedT>(limit / 10u);
        const auto limitMod10 = static_cast<UnsignedT>(limit % 10u);

        while (c && priv::isDigit(*c))
        {
            gotAny = true;

            const auto digit = static_cast<UnsignedT>(*c - '0');

            if (!overflow)
            {
                if (result > limitDiv10 || (result == limitDiv10 && digit > limitMod10))
                    overflow = true;
                else
                    result = static_cast<UnsignedT>(result * 10u + digit);
            }

            src.consume();
            c = src.peek();
        }

        if (!gotAny || overflow)
            return false;

        if constexpr (isUnsigned<T>)
        {
            if (isNegative)
                return false;

            out = static_cast<T>(result);
        }
        else
        {
            out = isNegative ? (result == 0u ? T{0} : static_cast<T>(-static_cast<T>(result - 1u) - T{1}))
                             : static_cast<T>(result);
        }

        return true;
    }
}


////////////////////////////////////////////////////////////
/// \brief `scnArg` for floats. Skips whitespace, then parses what
/// `fromChars` accepts: optional sign, digits with an optional `.`, an
/// optional exponent, or `inf` / `infinity` / `nan` / `nan(chars)`.
///
/// On a contiguous source, this is `fromChars` on `remaining()`, with no
/// length limit. Elsewhere, the token is copied into a scratch buffer of
/// `scnFloatScratchSize` bytes first: a longer token is consumed and
/// rejected, and so is one that `fromChars` would end early (`3em`,
/// `infin`), as bytes read past its end cannot be put back.
///
////////////////////////////////////////////////////////////
template <typename T, ScnSource S>
    requires isFloatingPoint<T>
[[nodiscard]] bool scnArg(S& src, T& out)
{
    scnSkipWhitespace(src);

    if constexpr (ContiguousScnSource<S>)
    {
        const StringView rem = src.remaining();
        const auto       r   = fromChars(rem.data(), rem.data() + rem.size(), out);

        src.advance(static_cast<SizeT>(r.ptr - rem.data()));
        return r.ec == FromCharsError::None;
    }
    else
    {
        char  tmp[scnFloatScratchSize];
        SizeT n = 0u; // keeps counting past the scratch, so that an overlong token fails

        auto c = src.peek();

        const auto append = [&]
        {
            if (n < sizeof(tmp))
                tmp[n] = *c;

            ++n;
            src.consume();
            c = src.peek();
        };

        const auto appendDigits = [&]
        {
            const SizeT before = n;

            while (c && priv::isDigit(*c))
                append();

            return n != before;
        };

        // Appends the longest matching prefix of `lowercaseWord`, ignoring case (`| 0x20` lowercases ASCII letters)
        const auto appendWord = [&](const char* lowercaseWord)
        {
            for (; *lowercaseWord != '\0' && c && (*c | 0x20) == *lowercaseWord; ++lowercaseWord)
                append();
        };

        if (c && (*c == '+' || *c == '-'))
            append();

        if (c && (*c | 0x20) == 'i')
        {
            appendWord("inf");

            if (c && (*c | 0x20) == 'i')
                appendWord("inity");
        }
        else if (c && (*c | 0x20) == 'n')
        {
            appendWord("nan");

            if (c && *c == '(')
            {
                append();

                while (c && (priv::isDigit(*c) || (*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || *c == '_'))
                    append();

                if (c && *c == ')')
                    append();
            }
        }
        else
        {
            bool anyDigit = appendDigits();

            if (c && *c == '.')
            {
                append();
                anyDigit = appendDigits() || anyDigit;
            }

            if (anyDigit && c && (*c | 0x20) == 'e')
            {
                append();

                if (c && (*c == '+' || *c == '-'))
                    append();

                appendDigits();
            }
        }

        if (n > sizeof(tmp))
            return false;

        const auto r = fromChars(tmp, tmp + n, out);
        return r.ec == FromCharsError::None && r.ptr == tmp + n;
    }
}


////////////////////////////////////////////////////////////
/// \brief `scnArg` for `bool`. Skips whitespace, then accepts:
///   - literal `true` or `false` (case-sensitive), or
///   - a single `'0'` / `'1'` digit.
///
/// Anything else returns `false`. The minimal-match strategy means
/// `1abc` parses as `1` and leaves `abc` on the source.
///
////////////////////////////////////////////////////////////
template <ScnSource S>
[[nodiscard]] bool scnArg(S& src, bool& out)
{
    scnSkipWhitespace(src);

    auto c = src.peek();

    if (!c)
        return false;

    if (*c == '0')
    {
        src.consume();

        out = false;
        return true;
    }

    if (*c == '1')
    {
        src.consume();

        out = true;
        return true;
    }

    // Match against `true` or `false` byte-by-byte. If the prefix matches
    // but the source runs out partway through, the parse fails -- and the
    // matched prefix has been consumed (`out` is left unspecified).
    const auto matchLiteral = [&](const char* const lit, const SizeT len, const bool value) -> bool
    {
        for (SizeT i = 0u; i < len; ++i)
        {
            auto pc = src.peek();

            if (!pc || *pc != lit[i])
                return false;

            src.consume();
        }

        out = value;
        return true;
    };

    if (*c == 't')
        return matchLiteral("true", 4u, true);

    if (*c == 'f')
        return matchLiteral("false", 5u, false);

    return false;
}


////////////////////////////////////////////////////////////
/// \brief Parse an unsigned integer in the given `radix`. Skips
/// whitespace, then consumes the maximal run of digits valid for the
/// chosen radix. No sign accepted -- matches `fromCharsRadix`, which
/// does the parsing on a contiguous source.
///
/// Returns `false` on EOF, no-digits, or overflow. Consumes the full
/// digit run regardless of overflow (matches the decimal `scnArg`
/// policy: source advances to a stable resume point).
///
/// Overflow is checked incrementally, so arbitrarily long inputs (e.g.
/// many leading zeroes) are accepted as long as the final value fits in `T`.
///
////////////////////////////////////////////////////////////
template <typename T, ScnSource S>
    requires(isIntegral<T> && isUnsigned<T> && !ZA_IS_SAME(T, bool))
[[nodiscard]] bool scnRadix(S& src, T& out, const Radix radix)
{
    scnSkipWhitespace(src);

    if constexpr (ContiguousScnSource<S>)
    {
        const StringView rem = src.remaining();
        const auto       r   = fromCharsRadix(rem.data(), rem.data() + rem.size(), out, radix);

        src.advance(static_cast<SizeT>(r.ptr - rem.data()));
        return r.ec == FromCharsError::None;
    }
    else
    {
        const unsigned int digitBits = priv::radixDigitBits(radix);
        ZA_ASSERT(digitBits != 0u && "Invalid radix");

        if (digitBits == 0u)
            return false;

        const unsigned int base = 1u << digitBits;

        // As in `fromCharsRadix`: shifting in another digit overflows iff any of the top `digitBits` bits is set
        const unsigned int overflowShift = sizeof(T) * 8u - digitBits;

        T    result   = 0;
        bool gotAny   = false;
        bool overflow = false;

        while (auto c = src.peek())
        {
            const unsigned int digitValue = priv::hexDigitValue(*c);
            if (digitValue >= base)
                break;

            gotAny = true;

            if (!overflow)
            {
                if ((result >> overflowShift) != 0u)
                    overflow = true;
                else
                    result = static_cast<T>((result << digitBits) | static_cast<T>(digitValue));
            }

            src.consume();
        }

        if (!gotAny || overflow)
            return false;

        out = result;
        return true;
    }
}

} // namespace za


////////////////////////////////////////////////////////////
/// \file
/// Built-in `scnArg` overloads for integers, floats, and `bool`,
/// plus `scnRadix<T>` for explicit-radix unsigned parsing.
///
/// Header-only. On contiguous sources, numbers are parsed in place by
/// `fromChars` / `fromCharsRadix`. Elsewhere, integers are parsed
/// incrementally (no length limit) and floats through a bounded scratch
/// buffer (see `scnFloatScratchSize`).
///
////////////////////////////////////////////////////////////
