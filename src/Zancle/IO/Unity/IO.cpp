// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/IO/IO.hpp"

#include "Zancle/IO/FileUtils.hpp"
#include "Zancle/IO/Path.hpp"

#include "Zancle/Err/Err.hpp"

#include "Zancle/Fmt/FmtToString.hpp"

#include "Zancle/Concurrency/Atomic.hpp"

#include "Zancle/String/String.hpp"
#include "Zancle/String/StringView.hpp"

#include "Zancle/Container/Vector.hpp"

#include "Zancle/Vocabulary/Optional.hpp"
#include "Zancle/Vocabulary/PassKey.hpp"

#include "Zancle/Base/Assert.hpp"
#include "Zancle/Base/IntTypes.hpp"
#include "Zancle/Base/PtrDiffT.hpp"
#include "Zancle/Base/ScopeGuard.hpp"
#include "Zancle/Base/SizeT.hpp"

#include "Zancle/Trait/IsSame.hpp"

#include <cerrno>
#include <cstdint>
#include <cstdio>

// Whole files are read through the OS API: the C++ iostream layer has overhead that becomes noticeable
// for the small/medium files Zancle typically loads.
#ifdef ZA_SYSTEM_WINDOWS
    #include "Zancle/Base/WindowsHeader.hpp"

    #include <fcntl.h>
    #include <io.h>
    #include <sys/stat.h>
#else
    #include <fcntl.h>
    #include <sys/stat.h>
    #include <sys/types.h>
    #include <unistd.h>
#endif

namespace
{
////////////////////////////////////////////////////////////
// Append the contents of a file to `target` via `fReadSome(char* buffer, SizeT size) -> PtrDiffT` (a single read:
// the number of bytes read, 0 at EOF, negative on error), skipping the zero-initialization a plain `resize` would
// do. A nonzero `sizeHint` (the size reported by the filesystem) is read once, ending early at EOF (sysfs files
// report 4096 bytes). A zero one may be wrong (`/proc` files, pipes), so the file is read until EOF in doubling
// chunks. On failure, `target` keeps its original contents instead of exposing partial data.
template <typename T>
[[nodiscard]] bool appendFileContents(T& target, const za::SizeT sizeHint, auto&& fReadSome)
{
    const za::SizeT origin = target.size();
    za::SizeT       read   = 0u;
    za::PtrDiffT    got    = 0;

    // Read into `buffer` (the storage after `origin`) until `capacity` bytes or EOF, and return the size to keep
    const auto fill = [&](char* const buffer, const za::SizeT capacity)
    {
        while (read < capacity && (got = fReadSome(buffer + read, capacity - read)) > 0)
            read += static_cast<za::SizeT>(got);

        return got < 0 ? origin : origin + read;
    };

    for (za::SizeT capacity = sizeHint != 0u ? sizeHint : 4096u;; capacity *= 2u)
    {
        if constexpr (ZA_IS_SAME(T, za::String))
        {
            target.resizeAndOverwrite(origin + capacity, [&](char* const buffer, za::SizeT) {
                return fill(buffer + origin, capacity);
            });
        }
        else
        {
            static_assert(ZA_IS_SAME(T, za::Vector<char>));

            target.reserve(origin + capacity);
            target.unsafeSetSize(fill(target.data() + origin, capacity));
        }

        if (got < 0)
            return false;

        if (read < capacity || sizeHint != 0u)
            return true;
    }
}


#ifdef ZA_SYSTEM_WINDOWS

////////////////////////////////////////////////////////////
// Post-open size/limit check used by the opener below. `handle` is closed on failure.
[[nodiscard]] bool nativeStatHandle(::HANDLE handle, za::SizeT& outSize)
{
    // The size of a pipe is only what it holds at the moment: 0 means "read until EOF"
    if (::GetFileType(handle) == FILE_TYPE_PIPE)
    {
        outSize = 0u;
        return true;
    }

    ::LARGE_INTEGER fileSize{};
    if (!::GetFileSizeEx(handle, &fileSize) || fileSize.QuadPart < 0)
    {
        ::CloseHandle(handle);
        return false;
    }

    // Guard against truncating a >SizeT file size on 32-bit builds.
    using ULL = unsigned long long;
    if (static_cast<ULL>(fileSize.QuadPart) > static_cast<ULL>(static_cast<za::SizeT>(-1)))
    {
        ::CloseHandle(handle);
        return false;
    }

    outSize = static_cast<za::SizeT>(fileSize.QuadPart);
    return true;
}


////////////////////////////////////////////////////////////
// Windows native: `CreateFileW` + `GetFileSizeEx` + `ReadFile`.
[[nodiscard]] bool nativeOpenAndStat(const za::Path& filename, ::HANDLE& outHandle, za::SizeT& outSize)
{
    // Share everything, like `_wfopen` (and thus `InFile` / `FileInputStream`) does: otherwise, opening
    // fails with a sharing violation while another process has the file open for writing (e.g. an
    // editor saving a shader that is being hot-reloaded)
    const ::HANDLE handle = ::CreateFileW(filename.c_str(),
                                          GENERIC_READ,
                                          FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                          nullptr,
                                          OPEN_EXISTING,
                                          FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN,
                                          nullptr);

    if (handle == INVALID_HANDLE_VALUE)
        return false;

    if (!nativeStatHandle(handle, outSize))
        return false;

    outHandle = handle;
    return true;
}


////////////////////////////////////////////////////////////
[[nodiscard]] za::PtrDiffT nativeReadSome(::HANDLE handle, char* const buffer, const za::SizeT size)
{
    // `ReadFile` takes a DWORD; cap each call at a safe chunk size.
    constexpr za::SizeT maxChunk = static_cast<za::SizeT>(0x7f'ff'ff'ffu);
    const ::DWORD       chunk    = static_cast<::DWORD>(size > maxChunk ? maxChunk : size);

    ::DWORD bytesRead = 0u;
    if (::ReadFile(handle, buffer, chunk, &bytesRead, nullptr))
        return static_cast<za::PtrDiffT>(bytesRead);

    // This is how the end of a pipe is reported
    return ::GetLastError() == ERROR_BROKEN_PIPE ? 0 : -1;
}


////////////////////////////////////////////////////////////
inline void nativeClose(::HANDLE handle)
{
    ::CloseHandle(handle);
}

#else

////////////////////////////////////////////////////////////
// Post-open size/limit check used by the opener below. `fd` is closed on failure.
[[nodiscard]] bool nativeStatFd(int fd, za::SizeT& outSize)
{
    struct ::stat st{};
    if (::fstat(fd, &st) != 0 || st.st_size < 0)
    {
        ::close(fd);
        return false;
    }

    using ULL = unsigned long long;
    if (static_cast<ULL>(st.st_size) > static_cast<ULL>(static_cast<za::SizeT>(-1)))
    {
        ::close(fd);
        return false;
    }

    // The size of anything but a regular file (e.g. a pipe) is meaningless: 0 means "read until EOF"
    outSize = S_ISREG(st.st_mode) ? static_cast<za::SizeT>(st.st_size) : za::SizeT{0};
    return true;
}


////////////////////////////////////////////////////////////
// POSIX native: `open` + `fstat` + `read`.
[[nodiscard]] bool nativeOpenAndStat(const za::Path& filename, int& outFd, za::SizeT& outSize)
{
    int fd = -1;

    do
    {
        fd = ::open(filename.c_str(), O_RDONLY | O_CLOEXEC);
    } while (fd < 0 && errno == EINTR);

    if (fd < 0)
        return false;

    if (!nativeStatFd(fd, outSize))
        return false;

    outFd = fd;
    return true;
}


////////////////////////////////////////////////////////////
[[nodiscard]] za::PtrDiffT nativeReadSome(const int fd, char* const buffer, const za::SizeT size)
{
    // On macOS, `read` fails for sizes above `INT_MAX`
    constexpr za::SizeT maxChunk = static_cast<za::SizeT>(0x7f'ff'ff'ffu);
    const za::SizeT     chunk    = size > maxChunk ? maxChunk : size;

    ::ssize_t got = -1;

    do
    {
        got = ::read(fd, buffer, chunk);
    } while (got < 0 && errno == EINTR);

    return static_cast<za::PtrDiffT>(got);
}


////////////////////////////////////////////////////////////
inline void nativeClose(int fd)
{
    ::close(fd);
}

#endif


////////////////////////////////////////////////////////////
// `isAppend` is meaningful only when `T == za::Vector<char>`: when true, the
// file's bytes are appended to `target` (preserving existing content); when
// false, `target` is replaced. For `za::String` it must be `false` and the
// behavior is replace. On failure, `target` is left empty (or unchanged if
// `isAppend`).
template <typename T>
bool readFromFileImpl(const za::Path& filename, T& target, const bool isAppend)
{
    ZA_ASSERT(!isAppend || ZA_IS_SAME(T, za::Vector<char>));

#ifdef ZA_SYSTEM_WINDOWS
    ::HANDLE handle = INVALID_HANDLE_VALUE;
#else
    int handle = -1;
#endif

    if (!isAppend)
        target.clear();

    za::SizeT size = 0u;
    if (!nativeOpenAndStat(filename, handle, size))
    {
        za::priv::errMsg("Failed to read from file '{}'", filename);
        return false;
    }

    ZA_SCOPE_GUARD({ nativeClose(handle); });

    if (!appendFileContents(target, size, [&](char* const buffer, const za::SizeT n) {
        return nativeReadSome(handle, buffer, n);
    }))
    {
        za::priv::errMsg("Failed to read the full contents of file '{}'", filename);
        return false;
    }

    return true;
}


////////////////////////////////////////////////////////////
// Unique among the live processes, so that their temporary file names rarely collide
[[nodiscard]] unsigned int getProcessId()
{
#ifdef ZA_SYSTEM_WINDOWS
    return static_cast<unsigned int>(::GetCurrentProcessId());
#else
    return static_cast<unsigned int>(::getpid());
#endif
}


////////////////////////////////////////////////////////////
// Create a file and open it for writing, failing with `EEXIST` if it already exists
[[nodiscard]] std::FILE* createNewFile(const za::Path& filename)
{
#ifdef ZA_SYSTEM_WINDOWS
    // The `fopen` mode letter "x" is an error in `msvcrt.dll`, which some MinGW toolchains use instead of the UCRT
    const int fd = ::_wopen(filename.c_str(), _O_WRONLY | _O_CREAT | _O_EXCL | _O_BINARY | _O_NOINHERIT, _S_IREAD | _S_IWRITE);

    if (fd == -1)
        return nullptr;

    std::FILE* const file = ::_fdopen(fd, "wb");

    if (file == nullptr) // e.g. too many open streams
    {
        ::_close(fd);
        (void)filename.removeFromDisk();
    }

    return file;
#else
    return za::openFile(filename, "wbx");
#endif
}

} // namespace


namespace za
{
////////////////////////////////////////////////////////////
bool writeToFile(const Path& filename, za::StringView contents)
{
    // Write everything to a new temporary file in the same directory (a rename is only atomic within
    // a filesystem), then replace `filename` with it. Exclusive creation gives each call its own
    // file, and refuses to follow a symbolic link planted at the temporary name.
    //
    // The temporary name does not contain the one of `filename`, which may be as long as the OS allows. It
    // has at most 11 characters, which fit in every directory that Windows creates within `MAX_PATH`.
    static constinit za::Atomic<unsigned int> nextTemporaryFileId{0u};

    const Path directory = filename.getParent();
    Path       temporaryFilename;
    std::FILE* file = nullptr;

    constexpr int maxAttempts = 100; // only reached on unexpected collisions, e.g. with leftover files

    for (int attempt = 1; file == nullptr; ++attempt)
    {
        // The multiplication keeps the names of processes with similar ids apart
        const unsigned int id = getProcessId() * 0x9E'37'79'B1u + nextTemporaryFileId.fetchAddRelaxed(1u);

        temporaryFilename = directory / za::fmtToString(".za{:x}", id);
        file              = createNewFile(temporaryFilename);

        if (file == nullptr && (errno != EEXIST || attempt == maxAttempts))
        {
            priv::errMsg("Failed to write to file '{}' (cannot create the temporary file)", filename);
            return false;
        }
    }

    const auto fail = [&](const char* const reason)
    {
        (void)temporaryFilename.removeFromDisk();
        priv::errMsg("Failed to write to file '{}' ({})", filename, reason);
        return false;
    };

    // Always close (before removing the file, which Windows forbids while it is open)
    const bool written = std::fwrite(contents.data(), 1u, contents.size(), file) == contents.size();
    const bool closed  = std::fclose(file) == 0;

    if (!written || !closed)
        return fail(written ? "error while closing" : "error while writing");

    // Atomic, and retried briefly on Windows, where a freshly written file is often held open for a
    // few milliseconds by other processes (e.g. antivirus scanners)
    if (!temporaryFilename.renameTo(filename))
        return fail("cannot replace the file");

    return true;
}


////////////////////////////////////////////////////////////
bool readFromFile(const Path& filename, za::String& target)
{
    return readFromFileImpl(filename, target, /* isAppend */ false);
}


////////////////////////////////////////////////////////////
bool readFromFile(const Path& filename, za::Vector<char>& target)
{
    return readFromFileImpl(filename, target, /* isAppend */ false);
}


////////////////////////////////////////////////////////////
bool appendFromFile(const Path& filename, za::Vector<char>& target)
{
    return readFromFileImpl(filename, target, /* isAppend */ true);
}


////////////////////////////////////////////////////////////
za::Vector<char>& getThreadLocalScratchCharBuffer()
{
    static thread_local za::Vector<char> buffer;
    return buffer;
}


////////////////////////////////////////////////////////////
namespace
{
////////////////////////////////////////////////////////////
// Map our `FileOpenMode` flags to a `fopen`-style mode string.
//
// `OutFile` is always opened for writing, so the table only distinguishes
// truncate-vs-append and text-vs-binary. `ate` truncates (like `std::ofstream`
// without `app` or `in`), and read-write (`in`) is not supported. Returns one of:
//     "w", "wb", "a", "ab"
[[nodiscard]] constexpr const char* mapOutFileOpenMode(const za::FileOpenMode mode) noexcept
{
    ZA_ASSERT((mode & za::FileOpenMode::in) == za::FileOpenMode::none && "`OutFile` cannot be opened for reading");

    const bool append = (mode & za::FileOpenMode::app) != za::FileOpenMode::none;
    const bool binary = (mode & za::FileOpenMode::bin) != za::FileOpenMode::none;

    if (append)
        return binary ? "ab" : "a";

    return binary ? "wb" : "w";
}


////////////////////////////////////////////////////////////
// Shared close helper for `OutFile` / `InFile` destructors and move
// assignment. Closes `file` if non-null and reports any `fclose` error
// via `errMsg`, tagged with `kindName` (e.g. "OutFile", "InFile") so the
// log line is attributable. A moved-from object has `file == nullptr`,
// which short-circuits to a no-op.
void closeAndReport(std::FILE* const file, const char* const kindName)
{
    if (file == nullptr)
        return;

    if (std::fclose(file) != 0)
        za::priv::errMsg("za::{}: `fclose` reported an error; buffered output may have been lost", kindName);
}


////////////////////////////////////////////////////////////
// Offsets as `PtrDiffT` (which may be 32-bit) from the 64-bit `tellFile`
[[nodiscard]] bool toPtrDiff(const za::I64 position, za::PtrDiffT& out) noexcept
{
    if (position < 0 || static_cast<za::I64>(static_cast<za::PtrDiffT>(position)) != position)
        return false;

    out = static_cast<za::PtrDiffT>(position);
    return true;
}

} // namespace


////////////////////////////////////////////////////////////
struct OutFile::Impl
{
    std::FILE* file; //!< Non-null on a live `OutFile`; null in a moved-from or closed object.
};


////////////////////////////////////////////////////////////
OutFile::OutFile(za::PassKey<OutFile>&&, void* file) noexcept : m_impl{static_cast<std::FILE*>(file)}
{
}


////////////////////////////////////////////////////////////
OutFile::~OutFile()
{
    closeAndReport(m_impl->file, "OutFile");
}


////////////////////////////////////////////////////////////
OutFile::OutFile(OutFile&& rhs) noexcept : m_impl{rhs.m_impl->file}
{
    rhs.m_impl->file = nullptr;
}


////////////////////////////////////////////////////////////
OutFile& OutFile::operator=(OutFile&& rhs) noexcept
{
    if (&rhs == this)
        return *this;

    closeAndReport(m_impl->file, "OutFile");

    m_impl->file     = rhs.m_impl->file;
    rhs.m_impl->file = nullptr;

    return *this;
}


////////////////////////////////////////////////////////////
za::Optional<OutFile> OutFile::open(const Path& filename, FileOpenMode mode)
{
    std::FILE* const file = openFile(filename, mapOutFileOpenMode(mode));
    if (file == nullptr)
        return za::nullOpt;

    // With `app`, the position before the first write is 0 on some platforms, and the end on others.
    // Failing to seek (e.g. in a pipe) is not an error, as every write appends anyway.
    if ((mode & FileOpenMode::ate) != FileOpenMode::none)
        (void)std::fseek(file, 0, SEEK_END);

    return za::makeOptional<OutFile>(za::PassKey<OutFile>{}, file);
}


////////////////////////////////////////////////////////////
bool OutFile::write(const char* data, za::SizeT size)
{
    if (m_impl->file == nullptr)
        return false;

    return std::fwrite(data, 1u, size, m_impl->file) == size;
}


////////////////////////////////////////////////////////////
bool OutFile::flush()
{
    if (m_impl->file == nullptr)
        return false;

    return std::fflush(m_impl->file) == 0;
}


////////////////////////////////////////////////////////////
bool OutFile::close()
{
    std::FILE* const file = m_impl->file;
    if (file == nullptr)
        return false;

    m_impl->file = nullptr;
    return std::fclose(file) == 0;
}


////////////////////////////////////////////////////////////
bool OutFile::seekPos(za::PtrDiffT absolutePos)
{
    if (m_impl->file == nullptr)
        return false;

    return seekFile(m_impl->file, static_cast<za::I64>(absolutePos), SEEK_SET);
}


////////////////////////////////////////////////////////////
bool OutFile::tellPos(za::PtrDiffT& out)
{
    if (m_impl->file == nullptr)
        return false;

    return toPtrDiff(tellFile(m_impl->file), out);
}


////////////////////////////////////////////////////////////
void OutFile::append(const char* data, za::SizeT n)
{
    // `AppendSink` adapter: best-effort, return value lost. The Fmt
    // pipeline buffers internally and only calls `append` once at the
    // end, so a discarded failure here at worst corrupts the on-disk
    // file silently. Use `write()` directly when that matters.
    (void)write(data, n);
}


////////////////////////////////////////////////////////////
namespace
{
////////////////////////////////////////////////////////////
// Map our `FileOpenMode` flags to a `fopen`-style mode string for input.
//
// `InFile` always opens for reading. The only meaningful distinction left
// is text vs. binary; `app` / `out` / `trunc` are not supported on the input
// side. `ate` (open at end) is handled separately by `open()` via a
// post-`fopen` seek -- mirroring `std::ios::ate` semantics.
[[nodiscard]] constexpr const char* mapInFileOpenMode(const za::FileOpenMode mode) noexcept
{
    ZA_ASSERT((mode & (za::FileOpenMode::out | za::FileOpenMode::app | za::FileOpenMode::trunc)) == za::FileOpenMode::none &&
              "`InFile` cannot be opened for writing");

    return (mode & za::FileOpenMode::bin) != za::FileOpenMode::none ? "rb" : "r";
}


////////////////////////////////////////////////////////////
// Map `SeekDir` to a stdio `SEEK_*` constant.
[[nodiscard]] constexpr int mapSeekDirToStdio(const za::SeekDir dir) noexcept
{
    switch (dir)
    {
        case za::SeekDir::beg:
            return SEEK_SET;
        case za::SeekDir::cur:
            return SEEK_CUR;
        default:
            ZA_ASSERT(dir == za::SeekDir::end);
            return SEEK_END;
    }
}

} // namespace


////////////////////////////////////////////////////////////
struct InFile::Impl
{
    std::FILE* file;   //!< Non-null on a live `InFile`; null only in a moved-from object.
    int        peeked; //!< 1-byte `ScnSource` cache: byte value cast through `unsigned char`, or sentinel below.
};


////////////////////////////////////////////////////////////
namespace
{
// `InFile::peek()` returns a single non-negative byte or EOF; the cache
// uses `-2` as its "empty" sentinel because that value is reserved (real
// `fgetc` only ever returns `[0, 255]` or `EOF == -1`).
constexpr int peekCacheEmpty = -2;
} // namespace


////////////////////////////////////////////////////////////
InFile::InFile(za::PassKey<InFile>&&, void* file) noexcept : m_impl{static_cast<std::FILE*>(file), peekCacheEmpty}
{
}


////////////////////////////////////////////////////////////
InFile::~InFile()
{
    closeAndReport(m_impl->file, "InFile");
}


////////////////////////////////////////////////////////////
InFile::InFile(InFile&& rhs) noexcept : m_impl{rhs.m_impl->file, rhs.m_impl->peeked}
{
    rhs.m_impl->file   = nullptr;
    rhs.m_impl->peeked = peekCacheEmpty;
}


////////////////////////////////////////////////////////////
InFile& InFile::operator=(InFile&& rhs) noexcept
{
    if (&rhs == this)
        return *this;

    closeAndReport(m_impl->file, "InFile");

    m_impl->file       = rhs.m_impl->file;
    m_impl->peeked     = rhs.m_impl->peeked;
    rhs.m_impl->file   = nullptr;
    rhs.m_impl->peeked = peekCacheEmpty;

    return *this;
}


////////////////////////////////////////////////////////////
za::Optional<InFile> InFile::open(const Path& filename, FileOpenMode mode)
{
    std::FILE* const file = openFile(filename, mapInFileOpenMode(mode));
    if (file == nullptr)
        return za::nullOpt;

    // `FileOpenMode::ate`: seek to end on open, matching `std::ios::ate`.
    // Callers query `tellPos()` immediately afterward to learn the file size.
    if ((mode & FileOpenMode::ate) != FileOpenMode::none)
    {
        if (std::fseek(file, 0, SEEK_END) != 0)
        {
            // Open succeeded but ate-seek failed; close out and report failure
            // so the caller doesn't see a half-initialized handle.
            (void)std::fclose(file);
            return za::nullOpt;
        }
    }

    return za::makeOptional<InFile>(za::PassKey<InFile>{}, file);
}


////////////////////////////////////////////////////////////
bool InFile::read(char* data, za::SizeT size, za::SizeT& bytesRead)
{
    if (m_impl->file == nullptr)
        return false;

    if (size == 0u)
    {
        bytesRead = 0u;
        return true;
    }

    za::SizeT prefix = 0u;

    // Deliver the peek-cached byte (if any) as the first byte of the read.
    if (m_impl->peeked != peekCacheEmpty && m_impl->peeked != EOF)
    {
        *data++ = static_cast<char>(static_cast<unsigned char>(m_impl->peeked));
        ++prefix;
        --size;
    }
    m_impl->peeked = peekCacheEmpty;

    if (size == 0u)
    {
        bytesRead = prefix;
        return true;
    }

    const za::SizeT got = std::fread(data, 1u, size, m_impl->file);

    // Short read = either EOF (`feof`) or true I/O error (`ferror`). The
    // first is normal -- the caller distinguishes via `isEOF()` after a
    // short read. The second is the failure we report.
    if (got != size && std::ferror(m_impl->file) != 0)
        return false;

    bytesRead = prefix + got;
    return true;
}


////////////////////////////////////////////////////////////
bool InFile::seekPos(za::PtrDiffT absolutePos)
{
    if (m_impl->file == nullptr)
        return false;

    if (absolutePos < 0 || !seekFile(m_impl->file, static_cast<za::I64>(absolutePos), SEEK_SET))
        return false;

    m_impl->peeked = peekCacheEmpty;
    return true;
}


////////////////////////////////////////////////////////////
bool InFile::seekPos(za::PtrDiffT offset, SeekDir dir)
{
    if (m_impl->file == nullptr)
        return false;

    // When a non-EOF peek cache is live, the raw FILE* cursor sits one
    // byte ahead of the logical cursor (we already pulled the cached byte
    // via `fgetc`). For `SeekDir::cur`, compensate so the seek lands at
    // the offset the caller expects. `tellPos` performs the symmetric
    // adjustment.
    if (dir == SeekDir::cur && m_impl->peeked != peekCacheEmpty && m_impl->peeked != EOF)
    {
        if (offset == PTRDIFF_MIN)
            return false;
        --offset;
    }

    if (!seekFile(m_impl->file, static_cast<za::I64>(offset), mapSeekDirToStdio(dir)))
        return false;

    m_impl->peeked = peekCacheEmpty;
    return true;
}


////////////////////////////////////////////////////////////
bool InFile::tellPos(za::PtrDiffT& out)
{
    if (m_impl->file == nullptr)
        return false;

    const za::I64 pos = tellFile(m_impl->file);
    if (pos < 0)
        return false;

    // A peeked-but-unconsumed byte sits one position "before" the FILE's
    // logical cursor (we already pulled it via `fgetc`). Adjust so callers
    // see a stable cursor across peek calls.
    const za::I64 adj = (m_impl->peeked != peekCacheEmpty && m_impl->peeked != EOF) ? 1 : 0;

    return toPtrDiff(pos - adj, out);
}


////////////////////////////////////////////////////////////
bool InFile::isEOF() const noexcept
{
    // While a peek-cached byte exists, we have not yet "reached" EOF from
    // the caller's point of view, even if the FILE's internal EOF flag is set
    // (which can happen if `fgetc` returned a byte but the next call would EOF).
    if (m_impl->peeked != peekCacheEmpty && m_impl->peeked != EOF)
        return false;

    return m_impl->file != nullptr && std::feof(m_impl->file) != 0;
}


////////////////////////////////////////////////////////////
za::Optional<char> InFile::peek()
{
    if (m_impl->file == nullptr)
        return za::nullOpt;

    if (m_impl->peeked == peekCacheEmpty)
        m_impl->peeked = std::fgetc(m_impl->file);

    if (m_impl->peeked == EOF)
        return za::nullOpt;

    return za::makeOptional(static_cast<char>(static_cast<unsigned char>(m_impl->peeked)));
}


////////////////////////////////////////////////////////////
void InFile::consume() noexcept
{
    // Pre: a successful `peek()` preceded this call. Drop the cache so
    // the next `peek()` pulls a fresh byte.
    m_impl->peeked = peekCacheEmpty;
}


} // namespace za
