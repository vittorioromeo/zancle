#pragma once

#include "Zancle/IO/FileInputStream.hpp"
#include "Zancle/IO/InputStream.hpp"
#include "Zancle/IO/Path.hpp"

#include "Zancle/Vocabulary/Optional.hpp"

#include "Zancle/Math/MinMax.hpp"

#include "Zancle/Base/SizeT.hpp"


namespace za::testing
{
////////////////////////////////////////////////////////////
/// \brief File stream whose `read` returns at most three bytes per call, however many are asked for
///
/// `za::InputStream::read` allows this, e.g. for streams that decompress or download their data piece by piece.
///
////////////////////////////////////////////////////////////
class PiecewiseInputStream : public InputStream
{
public:
    explicit PiecewiseInputStream(const Path& filename) : m_file(FileInputStream::open(filename).value())
    {
    }

    [[nodiscard]] za::Optional<za::SizeT> read(void* data, za::SizeT size) override
    {
        return m_file.read(data, za::min(size, za::SizeT{3u}));
    }

    [[nodiscard]] za::Optional<za::SizeT> seek(za::SizeT position) override
    {
        return m_file.seek(position);
    }

    [[nodiscard]] za::Optional<za::SizeT> tell() override
    {
        return m_file.tell();
    }

    [[nodiscard]] za::Optional<za::SizeT> getSize() override
    {
        return m_file.getSize();
    }

private:
    FileInputStream m_file;
};

} // namespace za::testing
