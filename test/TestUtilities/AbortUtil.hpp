// Header for Zancle unit tests.
//
// Checks that an operation aborts the program (or which signal terminates
// it), by running it in a forked child process. Only available
// (`ABORT_UTIL_AVAILABLE` defined) where processes can be forked: not on
// Windows or Emscripten.

#pragma once

#if __has_include(<unistd.h>) && __has_include(<sys/wait.h>) && __has_include(<sys/resource.h>) && !defined(__EMSCRIPTEN__)
    #define ABORT_UTIL_AVAILABLE
#endif


#ifdef ABORT_UTIL_AVAILABLE

////////////////////////////////////////////////////////////
// Run `fn` in a forked child process, with its `stderr` discarded, core
// dumps disabled, and a 10 second `alarm` (`SIGALRM`) in case it hangs
//
// Returns the signal that terminated the child, or `0` if it exited
// normally (or could not be run).
////////////////////////////////////////////////////////////
[[nodiscard]] int terminationSignalOf(void (*fn)());


////////////////////////////////////////////////////////////
// Returns `true` iff `terminationSignalOf(fn) == SIGABRT`
////////////////////////////////////////////////////////////
[[nodiscard]] bool abortsProgram(void (*fn)());

#endif
