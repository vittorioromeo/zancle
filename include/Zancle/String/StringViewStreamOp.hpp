#pragma once
// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/String/StringView.hpp"

#include "Zancle/Base/PtrDiffT.hpp"


namespace za
{
////////////////////////////////////////////////////////////
/// \brief Stream-insertion operator for `za::StringView`
///
/// Writes the viewed character range to any stream-like type that
/// exposes a `write(const char*, za::PtrDiffT)` member. Like any `write`,
/// it ignores the formatting state of the stream (e.g. `std::setw`).
///
////////////////////////////////////////////////////////////
template <typename StreamLike>
StreamLike& operator<<(StreamLike& stream, const StringView& stringView)
    requires(requires { stream.write(stringView.theData, static_cast<za::PtrDiffT>(stringView.theSize)); })
{
    stream.write(stringView.theData, static_cast<za::PtrDiffT>(stringView.theSize));
    return stream;
}

} // namespace za
