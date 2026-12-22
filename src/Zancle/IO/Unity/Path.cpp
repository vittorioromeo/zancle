// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/IO/Path.hpp"

#include "Zancle/Err/FmtPath.hpp"

#include "Zancle/Fmt/FmtResult.hpp"
#include "Zancle/Fmt/FmtSink.hpp"
#include "Zancle/Fmt/FmtSpec.hpp"

#include "Zancle/IO/PathUtils.hpp"

#include "Zancle/String/String.hpp"
#include "Zancle/String/StringView.hpp"
#include "Zancle/String/Utf.hpp"

#include "Zancle/Vocabulary/FunctionRef.hpp"
#include "Zancle/Vocabulary/Optional.hpp"

#include "Zancle/Base/IntTypes.hpp"
#include "Zancle/Base/Macros.hpp"
#include "Zancle/Base/Memcpy.hpp"
#include "Zancle/Base/SizeT.hpp"
#include "Zancle/Base/Strlen.hpp"

#include "Zancle/Trait/IsSame.hpp"

#include <filesystem> // also provides `std::chrono::file_clock` and `duration_cast`, see `getLastWriteTime...`
#include <string>
#include <system_error>

#include <cstdlib>

#ifdef _MSVC_STL_VERSION                   // defined by `<filesystem>` above
    #include "Zancle/Chrono/StdChrono.hpp" // `std::chrono::clock_cast`
#endif

#ifdef ZA_SYSTEM_WINDOWS
    #include "Zancle/Base/WindowsHeader.hpp"
#endif


namespace
{
////////////////////////////////////////////////////////////
[[nodiscard, gnu::always_inline]] constexpr char asciiToLower(const char c) noexcept
{
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c;
}


////////////////////////////////////////////////////////////
/// \brief `size` units of text at `data` as a string of type `T`
///
/// Both are UTF-8, UTF-16, or UTF-32, depending on their character sizes.
///
/// `std::filesystem::path`'s own conversions throw if the text is not valid
/// Unicode, and read `char` as the ANSI code page on Windows with MSVC and
/// libc++. The invalid parts are converted to U+FFFD here (and kept if both
/// encodings are the same, as no conversion is needed).
///
////////////////////////////////////////////////////////////
template <typename T, typename SourceChar>
[[nodiscard]] T convertText(const SourceChar* const data, const za::SizeT size)
{
    using Char = typename T::value_type;

    // Only a conversion to smaller units needs more of them than the source: at most 4 bytes per character, but
    // 1 unit for ASCII. Counting these exactly keeps short names in the small-string buffer.
    za::SizeT maxResultSize = size;

    if constexpr (sizeof(Char) < sizeof(SourceChar))
        for (za::SizeT i = 0u; i < size; ++i)
            maxResultSize += static_cast<char32_t>(data[i]) < 0x80u ? 0u : 4u / sizeof(Char) - 1u;

    T result;
    result.resize(maxResultSize);

    if constexpr (sizeof(Char) == sizeof(SourceChar))
    {
        ZA_MEMCPY(result.data(), data, size * sizeof(Char));
    }
    else
    {
        const SourceChar*       it        = data;
        const SourceChar* const end       = data + size;
        Char*                   resultEnd = result.data();

        while (it != end)
        {
            char32_t codepoint = 0u;
            it = za::Utf<sizeof(SourceChar) * 8u>::decode(it, end, codepoint, za::priv::replacementCharacter);

            if constexpr (ZA_IS_SAME(Char, wchar_t))
                resultEnd = za::priv::encodeWideImpl(codepoint, resultEnd, L'\0');
            else
                resultEnd = za::Utf<sizeof(Char) * 8u>::encode(codepoint, resultEnd, 0u);
        }

        result.resize(static_cast<za::SizeT>(resultEnd - result.data()));
    }

    return result;
}


////////////////////////////////////////////////////////////
/// \brief `std::filesystem::path` from `size` units of text at `data`
///
/// Text in the native encoding is used verbatim, so that every file name the
/// OS allows (unpaired surrogates on Windows, any bytes elsewhere) can be opened.
///
////////////////////////////////////////////////////////////
template <typename Char>
[[nodiscard]] std::filesystem::path fsPathFromText(const Char* const data, const za::SizeT size)
{
    if constexpr (ZA_IS_SAME(Char, std::filesystem::path::value_type))
        return std::filesystem::path(data, data + size);
    else
        return std::filesystem::path(convertText<std::filesystem::path::string_type>(data, size));
}


////////////////////////////////////////////////////////////
template <typename T>
[[nodiscard]] T fsPathToString(const std::filesystem::path& path)
{
    return convertText<T>(path.native().data(), path.native().size());
}


////////////////////////////////////////////////////////////
template <typename Char>
[[nodiscard]] za::SizeT nullTerminatedLength(const Char* str) noexcept
{
    za::SizeT length = 0u;

    while (str[length] != Char{})
        ++length;

    return length;
}


////////////////////////////////////////////////////////////
/// \brief Run `operation(ec) -> bool` (a filesystem modification), retrying briefly on transient Windows errors
///
/// On Windows, other processes (e.g. antivirus scanners, search indexers) commonly hold freshly
/// written or deleted files open for a few milliseconds. Meanwhile, replacing such a file fails with
/// an access or sharing error, and a deleted file lingers ("delete pending"), so that removing its
/// directory fails as not empty, and re-creating a just-removed directory fails as access denied.
/// Measured on Windows 11 with Defender: ~7% of renames over a freshly written file, ~3% of directory
/// removals right after removing their last file, and ~33% of directory re-creations fail this way.
///
/// Elsewhere (and on genuine errors) `operation` runs exactly once.
///
////////////////////////////////////////////////////////////
template <typename Operation>
[[nodiscard]] bool retryTransientErrors(Operation&& operation)
{
#ifdef ZA_SYSTEM_WINDOWS
    constexpr int maxAttempts = 10; // at most ~45ms of waiting

    for (int attempt = 1;; ++attempt)
    {
        std::error_code ec;
        if (operation(ec))
            return true;

        const bool transient = ec == std::errc::permission_denied || ec == std::errc::device_or_resource_busy ||
                               ec == std::errc::directory_not_empty;

        if (!transient || attempt == maxAttempts)
            return false;

        ::Sleep(static_cast<::DWORD>(attempt));
    }
#else
    std::error_code ec;
    return operation(ec);
#endif
}

} // namespace


namespace za
{
////////////////////////////////////////////////////////////
struct Path::Impl
{
    std::filesystem::path fsPath;
};


////////////////////////////////////////////////////////////
za::Optional<Path> Path::getTempDirectory()
{
    std::error_code ec;
    auto            tmp = std::filesystem::temp_directory_path(ec);

    if (ec)
        return za::nullOpt;

    return za::makeOptional(Path{0, &tmp});
}


////////////////////////////////////////////////////////////
za::Optional<Path> Path::getCurrentDirectory()
{
    std::error_code ec;
    auto            cwd = std::filesystem::current_path(ec);

    if (ec)
        return za::nullOpt;

    return za::makeOptional(Path{0, &cwd});
}


////////////////////////////////////////////////////////////
bool Path::setCurrentDirectory(const Path& path)
{
    std::error_code ec;
    std::filesystem::current_path(path.m_impl->fsPath, ec);
    return !ec;
}


////////////////////////////////////////////////////////////
za::Optional<Path> Path::getHomeDirectory()
{
#ifdef ZA_SYSTEM_WINDOWS
    // Wide: the narrow environment uses the ANSI code page, which cannot represent every user name
    if (const wchar_t* const userProfile = ::_wgetenv(L"USERPROFILE"))
        return za::makeOptional(Path{userProfile});
#else
    if (const char* const home = std::getenv("HOME"))
        return za::makeOptional(Path{home});
#endif

    return za::nullOpt;
}


////////////////////////////////////////////////////////////
Path::Path() = default;


////////////////////////////////////////////////////////////
Path::Path(const char* source) : Path(0, source, ZA_STRLEN(source))
{
}


////////////////////////////////////////////////////////////
Path::Path(const wchar_t* source) : Path(0, source, nullTerminatedLength(source))
{
}


////////////////////////////////////////////////////////////
Path::Path(const char32_t* source) : Path(0, source, nullTerminatedLength(source))
{
}


////////////////////////////////////////////////////////////
Path::Path(int, const void* fsPath) : m_impl{*static_cast<const std::filesystem::path*>(fsPath)}
{
}


////////////////////////////////////////////////////////////
Path::Path(int, void* fsPath) : m_impl{ZA_MOVE(*static_cast<std::filesystem::path*>(fsPath))}
{
}


////////////////////////////////////////////////////////////
Path::Path(int, const char* data, const za::SizeT size) : m_impl{fsPathFromText(data, size)}
{
}


////////////////////////////////////////////////////////////
Path::Path(int, const wchar_t* data, const za::SizeT size) : m_impl{fsPathFromText(data, size)}
{
}


////////////////////////////////////////////////////////////
Path::Path(int, const char32_t* data, const za::SizeT size) : m_impl{fsPathFromText(data, size)}
{
}


////////////////////////////////////////////////////////////
Path::~Path()                          = default;
Path::Path(const Path&)                = default;
Path& Path::operator=(const Path&)     = default;
Path::Path(Path&&) noexcept            = default;
Path& Path::operator=(Path&&) noexcept = default;


////////////////////////////////////////////////////////////
Path Path::getFilename() const
{
    auto fn = m_impl->fsPath.filename();
    return Path{0, &fn};
}


////////////////////////////////////////////////////////////
Path Path::getStem() const
{
    auto s = m_impl->fsPath.stem();
    return Path{0, &s};
}


////////////////////////////////////////////////////////////
Path Path::getExtension() const
{
    auto ext = m_impl->fsPath.extension();
    return Path{0, &ext};
}


////////////////////////////////////////////////////////////
za::Optional<Path> Path::getAbsolute() const
{
    std::error_code ec;
    auto            abs = std::filesystem::absolute(m_impl->fsPath, ec);

    if (ec)
        return za::nullOpt;

    return za::makeOptional(Path{0, &abs});
}


////////////////////////////////////////////////////////////
Path Path::getParent() const
{
    auto p = m_impl->fsPath.parent_path();
    return Path{0, &p};
}


////////////////////////////////////////////////////////////
const Path::value_type* Path::c_str() const
{
    return m_impl->fsPath.c_str();
}


////////////////////////////////////////////////////////////
bool Path::empty() const
{
    return m_impl->fsPath.empty();
}


////////////////////////////////////////////////////////////
bool Path::exists() const
{
    std::error_code ec;
    return std::filesystem::exists(m_impl->fsPath, ec);
}


////////////////////////////////////////////////////////////
bool Path::isDirectory() const
{
    std::error_code ec;
    return std::filesystem::is_directory(m_impl->fsPath, ec);
}


////////////////////////////////////////////////////////////
bool Path::isRegularFile() const
{
    std::error_code ec;
    return std::filesystem::is_regular_file(m_impl->fsPath, ec);
}


////////////////////////////////////////////////////////////
bool Path::isSymlink() const
{
    std::error_code ec;
    return std::filesystem::is_symlink(m_impl->fsPath, ec);
}


////////////////////////////////////////////////////////////
za::Optional<za::U64> Path::getFileSize() const
{
    std::error_code ec;
    const auto      size = std::filesystem::file_size(m_impl->fsPath, ec);

    if (ec)
        return za::nullOpt;

    return za::makeOptional(static_cast<za::U64>(size));
}


////////////////////////////////////////////////////////////
za::Optional<za::I64> Path::getLastWriteTimeSecondsSinceEpoch() const
{
    std::error_code ec;
    const auto      ftime = std::filesystem::last_write_time(m_impl->fsPath, ec);

    if (ec)
        return za::nullOpt;

#ifdef _MSVC_STL_VERSION // no `file_clock::to_sys` (also with clang-cl)
    const auto sysTime = std::chrono::clock_cast<std::chrono::system_clock>(ftime);
#else
    const auto sysTime = std::chrono::file_clock::to_sys(ftime);
#endif
    const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(sysTime.time_since_epoch()).count();
    return za::makeOptional(static_cast<za::I64>(seconds));
}


////////////////////////////////////////////////////////////
bool Path::extensionIs(const za::StringView str) const
{
    // Delegate the "what is the extension substring" decision to
    // `std::filesystem::path::extension()` so we always match its
    // semantics for `.`, `..`, leading-dot stems, etc. Compare in UTF-8,
    // like `str`: on Windows, narrowing the native UTF-16 code units would
    // make non-ASCII characters alias ASCII ones (e.g. U+0170 as 'p').
    // Typical extensions like `.png` fit in the small-string buffer.
    const auto ext = fsPathToString<za::String>(m_impl->fsPath.extension());

    if (ext.size() != str.size())
        return false;

    for (za::SizeT i = 0u; i < ext.size(); ++i)
        if (asciiToLower(ext[i]) != asciiToLower(str[i]))
            return false;

    return true;
}


////////////////////////////////////////////////////////////
bool Path::hasParent() const
{
    return m_impl->fsPath.has_parent_path();
}


////////////////////////////////////////////////////////////
bool Path::removeFromDisk() const
{
    // A missing path yields `false` without an error, and is not retried
    return retryTransientErrors([&](std::error_code& ec) { return std::filesystem::remove(m_impl->fsPath, ec) && !ec; });
}


////////////////////////////////////////////////////////////
bool Path::copyFileTo(const Path& path) const
{
    std::error_code ec;
    return std::filesystem::copy_file(m_impl->fsPath, path.m_impl->fsPath, ec) && !ec;
}


////////////////////////////////////////////////////////////
bool Path::createLeafDirectory() const
{
    // An existing directory yields `false` without an error, and is not retried
    return retryTransientErrors([&](std::error_code& ec)
    { return std::filesystem::create_directory(m_impl->fsPath, ec) && !ec; });
}


////////////////////////////////////////////////////////////
bool Path::createDirectoryTree() const
{
    return retryTransientErrors([&](std::error_code& ec)
    {
        const bool created = std::filesystem::create_directories(m_impl->fsPath, ec);

        // `create_directories` returns false when the path already exists; that's not an error.
        return !ec && (created || std::filesystem::is_directory(m_impl->fsPath, ec));
    });
}


////////////////////////////////////////////////////////////
bool Path::renameTo(const Path& target) const
{
    return retryTransientErrors([&](std::error_code& ec)
    {
        std::filesystem::rename(m_impl->fsPath, target.m_impl->fsPath, ec);
        return !ec;
    });
}


////////////////////////////////////////////////////////////
bool Path::forEachEntry(za::FunctionRef<void(const Path&)> callback) const
{
    std::error_code                     ec;
    std::filesystem::directory_iterator it(m_impl->fsPath, ec);

    if (ec)
        return false;

    // Check `ec` after every `increment`: on error, the iterator becomes the end
    // iterator, which would otherwise end the loop as if the listing were complete
    for (const std::filesystem::directory_iterator end; it != end;)
    {
        const auto& entryPath = it->path();
        callback(Path{0, &entryPath});

        it.increment(ec);
        if (ec)
            return false;
    }

    return true;
}

////////////////////////////////////////////////////////////
Path& Path::operator/=(const Path& rhs)
{
    // libc++ appends the separator before it reads the right-hand side
    if (&rhs == this)
        return *this = *this / rhs;

    m_impl->fsPath /= rhs.m_impl->fsPath;
    return *this;
}


////////////////////////////////////////////////////////////
Path operator/(const Path& lhs, const Path& rhs)
{
    auto joined = lhs.m_impl->fsPath / rhs.m_impl->fsPath;
    return Path{0, &joined};
}


////////////////////////////////////////////////////////////
Path operator/(Path&& lhs, const Path& rhs)
{
    lhs /= rhs;
    return ZA_MOVE(lhs);
}


////////////////////////////////////////////////////////////
Path& Path::operator+=(const Path& rhs)
{
    m_impl->fsPath += rhs.m_impl->fsPath;
    return *this;
}


////////////////////////////////////////////////////////////
Path operator+(const Path& lhs, const Path& rhs)
{
    auto result = lhs.m_impl->fsPath;
    result += rhs.m_impl->fsPath;
    return Path{0, &result};
}


////////////////////////////////////////////////////////////
template <typename T>
T Path::to() const
{
    if constexpr (ZA_IS_SAME(T, std::filesystem::path))
        return m_impl->fsPath;
    else if constexpr (ZA_IS_SAME(T, za::String) || ZA_IS_SAME(T, std::string) || ZA_IS_SAME(T, std::u8string) ||
                       ZA_IS_SAME(T, std::u32string) || ZA_IS_SAME(T, std::wstring))
        return fsPathToString<T>(m_impl->fsPath);
    else
        static_assert(false,
                      "za::Path::to<T>(): unsupported target type. Supported: std::filesystem::path, "
                      "za::String, std::string, std::u8string, std::u32string, std::wstring.");
}


////////////////////////////////////////////////////////////
bool Path::operator==(const Path& rhs) const
{
    return m_impl->fsPath == rhs.m_impl->fsPath;
}


////////////////////////////////////////////////////////////
bool Path::operator==(const char* str) const
{
    return *this == Path{str};
}


////////////////////////////////////////////////////////////
bool Path::operator==(const wchar_t* str) const
{
    return *this == Path{str};
}


////////////////////////////////////////////////////////////
bool Path::operator==(const char32_t* str) const
{
    return *this == Path{str};
}


////////////////////////////////////////////////////////////
template ZA_SYSTEM_API std::filesystem::path Path::to<std::filesystem::path>() const;
template ZA_SYSTEM_API std::string Path::to<std::string>() const;
template ZA_SYSTEM_API za::String Path::to<za::String>() const;
template ZA_SYSTEM_API std::u8string Path::to<std::u8string>() const;
template ZA_SYSTEM_API std::u32string Path::to<std::u32string>() const;
template ZA_SYSTEM_API std::wstring Path::to<std::wstring>() const;


// `operator<<(std::ostream&, const Path&)` is a template in `PathStreamOp.hpp`, so that the library
// itself never includes `<ostream>` (which pulls in `<format>`).


////////////////////////////////////////////////////////////
za::FmtResult fmtArg(za::FmtSink& sink, const Path& path, const za::FmtSpec&)
{
    // Same rationale as the stream-insertion operator above: emit UTF-8 to avoid
    // locale-dependent encoding of `std::filesystem::path` on Windows.
    const auto u8 = path.to<za::String>();
    return sink.append(u8.data(), u8.size());
}

} // namespace za


////////////////////////////////////////////////////////////
namespace za::priv
{
////////////////////////////////////////////////////////////
za::FmtResult fmtArg(za::FmtSink& sink, const PathDebugFormatter& dbg, const za::FmtSpec&)
{
    // Two debug lines: input path + resolved absolute path (or sentinel).
    ZA_FMT_TRY(sink.append("    Provided path: ", 19u));
    ZA_FMT_TRY(fmtArg(sink, dbg.path, za::FmtSpec{}));
    ZA_FMT_TRY(sink.appendChar('\n'));

    ZA_FMT_TRY(sink.append("    Absolute path: ", 19u));

    if (const auto abs = dbg.path.getAbsolute(); abs.hasValue())
        return fmtArg(sink, *abs, za::FmtSpec{});

    return sink.append("<unavailable>", 13u);
}

} // namespace za::priv
