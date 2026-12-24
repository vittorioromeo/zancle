#pragma once
// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Config.hpp"

#include "Zancle/Vocabulary/Optional.hpp"

#include "Zancle/Base/SizeT.hpp"


namespace za
{
////////////////////////////////////////////////////////////
/// \brief Abstract class for custom file input streams
///
////////////////////////////////////////////////////////////
class ZA_SYSTEM_API InputStream
{
public:
    ////////////////////////////////////////////////////////////
    /// \brief Virtual destructor
    ///
    ////////////////////////////////////////////////////////////
    virtual ~InputStream() = default;

    ////////////////////////////////////////////////////////////
    /// \brief Read up to `size` bytes into `data`, advancing the reading position
    ///
    /// Fewer than `size` bytes may be read at any time (e.g. one decompressed
    /// block), but 0 only at the end of the stream.
    ///
    /// \return Number of bytes actually read, or `za::nullOpt` on error
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] virtual za::Optional<za::SizeT> read(void* data, za::SizeT size) = 0;

    ////////////////////////////////////////////////////////////
    /// \brief Move the reading position to `position` (offset from the beginning)
    ///
    /// \return Position actually sought to, or `za::nullOpt` on error
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] virtual za::Optional<za::SizeT> seek(za::SizeT position) = 0;

    ////////////////////////////////////////////////////////////
    /// \brief Current reading position, or `za::nullOpt` on error
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] virtual za::Optional<za::SizeT> tell() = 0;

    ////////////////////////////////////////////////////////////
    /// \brief Total number of bytes in the stream, or `za::nullOpt` on error
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] virtual za::Optional<za::SizeT> getSize() = 0;
};

} // namespace za


////////////////////////////////////////////////////////////
/// \class za::InputStream
/// \ingroup system
///
/// This class allows users to define their own file input sources
/// from which Zancle can load resources.
///
/// Zancle resource classes like `za::Texture` and
/// `za::SoundBuffer` provide `loadFromFile` and `loadFromMemory` functions,
/// which read data from conventional sources. However, if you
/// have data coming from a different source (over a network,
/// embedded, encrypted, compressed, etc) you can derive your
/// own class from `za::InputStream` and load Zancle resources with
/// their `loadFromStream` function.
///
/// Usage example:
/// \code
/// // custom stream class that reads from inside a zip file
/// class ZipStream : public za::InputStream
/// {
/// public:
///
///     ZipStream(const std::string& archive);
///
///     [[nodiscard]] bool open(const za::Path& filename);
///
///     [[nodiscard]] za::Optional<za::SizeT> read(void* data, za::SizeT size) override;
///
///     [[nodiscard]] za::Optional<za::SizeT> seek(za::SizeT position) override;
///
///     [[nodiscard]] za::Optional<za::SizeT> tell() override;
///
///     [[nodiscard]] za::Optional<za::SizeT> getSize() override;
///
/// private:
///
///     ...
/// };
///
/// // now you can load textures...
/// ZipStream textureStream("resources.zip");
///
/// if (!textureStream.open("images/img.png"))
/// {
///     // Handle error...
/// }
///
/// const auto texture = za::Texture::loadFromStream(textureStream).value();
///
/// // musics (the stream must outlive the reader)...
/// ZipStream musicStream("resources.zip");
///
/// if (!musicStream.open("musics/msc.ogg"))
/// {
///     // Handle error...
/// }
///
/// auto      musicReader = za::MusicReader::openFromStream(musicStream).value();
/// za::Music music(playbackDevice, musicReader);
///
/// // etc.
/// \endcode
///
/// \see `FileInputStream`, `MemoryInputStream`
///
////////////////////////////////////////////////////////////
