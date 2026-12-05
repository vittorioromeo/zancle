#include "AbortUtil.hpp"

#ifdef ABORT_UTIL_AVAILABLE

    #include <fcntl.h>
    #include <signal.h>
    #include <stdio.h>
    #include <sys/resource.h>
    #include <sys/wait.h>
    #include <unistd.h>

    #ifdef __linux__
        #include <sys/prctl.h>
    #endif


////////////////////////////////////////////////////////////
int terminationSignalOf(void (*const fn)())
{
    // Otherwise the child could write the parent's pending output a second time
    fflush(nullptr);

    const pid_t pid = fork();

    if (pid == -1)
        return 0;

    if (pid == 0)
    {
        // Child: discard the expected failure report, write no core dump, and do not hang forever
        if (const int devNull = open("/dev/null", O_WRONLY); devNull != -1)
            dup2(devNull, STDERR_FILENO);

        const rlimit noCoreDump{0, 0};
        setrlimit(RLIMIT_CORE, &noCoreDump);

    #ifdef __linux__
        // A `core_pattern` that pipes to a program (systemd-coredump, apport) ignores `RLIMIT_CORE`: each
        // crash would still be handed to it (about 60 ms each). A non-dumpable process is not.
        prctl(PR_SET_DUMPABLE, 0);
    #endif

        alarm(10);

        fn();
        _exit(0);
    }

    int status = 0;

    if (waitpid(pid, &status, 0) != pid)
        return 0;

    return WIFSIGNALED(status) ? WTERMSIG(status) : 0;
}


////////////////////////////////////////////////////////////
bool abortsProgram(void (*const fn)())
{
    return terminationSignalOf(fn) == SIGABRT;
}

#endif
