// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/IO/FileUtils.hpp"

#include "Zancle/IO/Path.hpp"

#include "Zancle/Base/Assert.hpp"
#include "Zancle/Base/IntTypes.hpp"

#include <cstdio>

#ifndef ZA_SYSTEM_WINDOWS
    #include <sys/types.h> // `off_t`
#endif


namespace za
{
////////////////////////////////////////////////////////////
std::FILE* openFile(const Path& filename, const char* const mode)
{
    // `fopen` modes are short ASCII strings (e.g. "rb", "w+b"). The appended flag keeps the file
    // from leaking into child processes (`O_CLOEXEC` on POSIX, non-inheritable handle on Windows).
#ifdef ZA_SYSTEM_WINDOWS
    using ModeChar                     = wchar_t;
    constexpr ModeChar closeOnExecFlag = L'N';
#else
    using ModeChar                     = char;
    constexpr ModeChar closeOnExecFlag = 'e';
#endif

    ModeChar fullMode[8]{};

    int i = 0;
    for (; mode[i] != '\0'; ++i)
    {
        ZA_ASSERT(i < 6 && "unexpectedly long `fopen` mode");
        fullMode[i] = static_cast<ModeChar>(mode[i]);
    }

    fullMode[i] = closeOnExecFlag;

#ifdef ZA_SYSTEM_WINDOWS
    return ::_wfopen(filename.c_str(), fullMode);
#else
    return std::fopen(filename.c_str(), fullMode);
#endif
}


////////////////////////////////////////////////////////////
bool seekFile(std::FILE* const file, const za::I64 offset, const int origin)
{
#ifdef ZA_SYSTEM_WINDOWS
    return ::_fseeki64(file, offset, origin) == 0;
#else
    // `off_t` may be 32-bit (e.g. 32-bit Linux without `_FILE_OFFSET_BITS=64`)
    if (static_cast<za::I64>(static_cast<off_t>(offset)) != offset)
        return false;

    return ::fseeko(file, static_cast<off_t>(offset), origin) == 0;
#endif
}


////////////////////////////////////////////////////////////
za::I64 tellFile(std::FILE* const file)
{
#ifdef ZA_SYSTEM_WINDOWS
    return ::_ftelli64(file);
#else
    return static_cast<za::I64>(::ftello(file));
#endif
}

} // namespace za
