#include "AbortUtil.hpp"

#ifdef ABORT_UTIL_AVAILABLE

    #include <fcntl.h>
    #include <signal.h>
    #include <stdio.h>
    #include <sys/wait.h>
    #include <unistd.h>


////////////////////////////////////////////////////////////
bool abortsProgram(void (*const fn)())
{
    // Otherwise the child could write the parent's pending output a second time
    fflush(nullptr);

    const pid_t pid = fork();

    if (pid == -1)
        return false;

    if (pid == 0)
    {
        // Child: discard the expected failure report
        if (const int devNull = open("/dev/null", O_WRONLY); devNull != -1)
            dup2(devNull, STDERR_FILENO);

        fn();
        _exit(0);
    }

    int status = 0;

    if (waitpid(pid, &status, 0) != pid)
        return false;

    return WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT;
}

#endif
