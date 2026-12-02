// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Err/SignalErrHandler.hpp"

#include "Zancle/Err/Err.hpp"

#include "Zancle/Base/SizeT.hpp"

#include <csignal>

#ifdef ZA_SYSTEM_WINDOWS
    #include <io.h>
#else
    #include <unistd.h>
#endif


namespace za::priv
{
namespace
{
////////////////////////////////////////////////////////////
template <za::SizeT N>
void writeStderr(const char (&msg)[N]) noexcept
{
#ifdef ZA_SYSTEM_WINDOWS
    (void)::_write(2, msg, static_cast<unsigned int>(N - 1u));
#else
    (void)::write(STDERR_FILENO, msg, N - 1u);
#endif
}


////////////////////////////////////////////////////////////
void fatalSignalHandler(const int sig) noexcept
{
    // Restore the default action first, so a fault inside this handler terminates.
    std::signal(sig, SIG_DFL);

    // No `errMsg` here: it allocates and takes the err mutex, so it deadlocks if the
    // signal interrupted `malloc` or an emission on this thread. `write` is signal-safe.
    switch (sig)
    {
        case SIGSEGV:
            writeStderr("[[ZANCLE ERROR]]: FATAL SIGNAL: SIGSEGV\n");
            break;
        case SIGILL:
            writeStderr("[[ZANCLE ERROR]]: FATAL SIGNAL: SIGILL\n");
            break;
        case SIGABRT:
            writeStderr("[[ZANCLE ERROR]]: FATAL SIGNAL: SIGABRT\n");
            break;
        case SIGFPE:
            writeStderr("[[ZANCLE ERROR]]: FATAL SIGNAL: SIGFPE\n");
            break;
    }

    priv::tryPrintStackTraceForFatalSignal();

    // Re-raise with the default action, so the process still crashes (and dumps core) with the original signal.
    std::raise(sig);
}

} // namespace


////////////////////////////////////////////////////////////
void installSignalErrHandler() noexcept
{
    std::signal(SIGSEGV, &fatalSignalHandler);
    std::signal(SIGILL, &fatalSignalHandler);
    std::signal(SIGABRT, &fatalSignalHandler);
    std::signal(SIGFPE, &fatalSignalHandler);
}

} // namespace za::priv
