// Header for Zancle unit tests.
//
// Checks that an operation aborts the program, by running it in a forked
// child process. Only available (`ABORT_UTIL_AVAILABLE` defined) where
// processes can be forked: not on Windows or Emscripten.

#pragma once

#if __has_include(<unistd.h>) && __has_include(<sys/wait.h>) && !defined(__EMSCRIPTEN__)
    #define ABORT_UTIL_AVAILABLE
#endif


#ifdef ABORT_UTIL_AVAILABLE

////////////////////////////////////////////////////////////
// Run `fn` in a forked child process (with its `stderr` discarded)
//
// Returns `true` iff the child was terminated by `SIGABRT`.
////////////////////////////////////////////////////////////
[[nodiscard]] bool abortsProgram(void (*fn)());

#endif
