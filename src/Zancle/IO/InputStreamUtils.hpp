#pragma once
// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/IO/InputStream.hpp"

#include "Zancle/Vocabulary/Optional.hpp"

#include "Zancle/Base/SizeT.hpp"


namespace za::priv
{
////////////////////////////////////////////////////////////
/// \brief Read `size` bytes into `data`, however few of them each call of `stream.read` returns
///
/// \return Number of bytes read (less than `size` only at the end of the stream or before an error, so that
///         decoders can use what precedes it), or `za::nullOpt` if an error occurred before any byte was read
///
////////////////////////////////////////////////////////////
[[nodiscard]] inline za::Optional<za::SizeT> readFully(InputStream& stream, void* const data, const za::SizeT size)
{
    za::SizeT total = 0u;

    while (total < size)
    {
        const za::Optional<za::SizeT> count = stream.read(static_cast<char*>(data) + total, size - total);

        if (!count.hasValue() && total == 0u)
            return za::nullOpt;

        if (!count.hasValue() || *count == 0u)
            break;

        total += *count;
    }

    return za::makeOptional(total);
}

} // namespace za::priv
