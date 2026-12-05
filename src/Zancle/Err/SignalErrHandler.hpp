#pragma once
// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Config.hpp" // IWYU pragma: keep


namespace za::priv
{
////////////////////////////////////////////////////////////
/// \brief Install `SIGSEGV`, `SIGILL`, `SIGABRT` and `SIGFPE` handlers that
/// write the signal name and a best-effort stack trace to `stderr` (bypassing
/// the err sink), then re-raise the signal with its default action.
////////////////////////////////////////////////////////////
ZA_SYSTEM_API void installSignalErrHandler() noexcept;


////////////////////////////////////////////////////////////
/// \brief Print the stack trace to `stderr`, unless the err mutex is held
///
/// Never waits: the signal may have interrupted an emission on this thread.
/// Not async-signal-safe (`libbacktrace` allocates).
////////////////////////////////////////////////////////////
void tryPrintStackTraceForFatalSignal();

} // namespace za::priv
