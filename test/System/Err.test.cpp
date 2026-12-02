#include "Tst/Tst.hpp"

#include "Zancle/Err/Err.hpp"

#include "Zancle/String/String.hpp"
#include "Zancle/String/StringView.hpp"

#include "Zancle/Base/SizeT.hpp"

#if defined(ZA_SYSTEM_LINUX_OR_BSD) || defined(ZA_SYSTEM_MACOS)
    #include <fcntl.h>
    #include <sys/resource.h>
    #include <sys/wait.h>
    #include <unistd.h>

    #include <csignal>

namespace za::priv
{
// Declared in the private `src/Zancle/Err/SignalErrHandler.hpp`, which is not on the test include path.
ZA_SYSTEM_API void installSignalErrHandler() noexcept;
} // namespace za::priv
#endif


namespace
{
////////////////////////////////////////////////////////////
struct CapturingErrSink
{
    za::String captured;

    static void append(void* ctx, const char* data, za::SizeT size)
    {
        static_cast<CapturingErrSink*>(ctx)->captured.append(data, size);
    }
};


////////////////////////////////////////////////////////////
struct ScopedErrSink
{
    explicit ScopedErrSink(CapturingErrSink& sink)
    {
        za::priv::setErrSink(&CapturingErrSink::append, &sink);
    }

    ~ScopedErrSink()
    {
        za::priv::setErrSink(nullptr, nullptr); // restore default
    }

    ScopedErrSink(const ScopedErrSink&)            = delete;
    ScopedErrSink& operator=(const ScopedErrSink&) = delete;
};
} // namespace


////////////////////////////////////////////////////////////
TEST_CASE("[System] priv::errMsg")
{
    SECTION("errMsg writes prefixed content + trailing newline through the installed sink")
    {
        CapturingErrSink    sink;
        const ScopedErrSink scoped{sink};

        za::priv::errMsg("hello {}", 42);

        CHECK(sink.captured.find("[[ZANCLE ERROR]]: hello 42") != za::String::nPos);
        // Single-line emission ends with a newline.
        CHECK(sink.captured.find('\n') != za::String::nPos);
    }

    SECTION("errMsgMulti omits the trailing newline + stack trace")
    {
        CapturingErrSink    sink;
        const ScopedErrSink scoped{sink};

        za::priv::errMsgMulti("partial message no trailing");

        CHECK(sink.captured == za::String{"[[ZANCLE ERROR]]: partial message no trailing"});
    }

    SECTION("ErrMsgScope composes multiple format calls into one emission")
    {
        CapturingErrSink    sink;
        const ScopedErrSink scoped{sink};

        {
            za::priv::ErrMsgScope scope;
            scope.disableTrailing();
            scope.fmt("line A {}", 1);
            scope.append("\n");
            scope.fmt("line B {}", 2);
        }

        CHECK(sink.captured == za::String{"[[ZANCLE ERROR]]: line A 1\nline B 2"});
    }

    SECTION("Setting a null sink restores the default (writes to stderr; just verifies it doesn't crash)")
    {
        za::priv::setErrSink(nullptr, nullptr);
        // No observable assertion -- this section guarantees the default path exists.
    }

    SECTION("Output larger than the staging buffer goes through the heap path")
    {
        CapturingErrSink    sink;
        const ScopedErrSink scoped{sink};

        za::String big;
        for (int i = 0; i < 100; ++i)
            big += za::String{"0123456789"}; // 1000 chars

        za::priv::errMsgMulti("{}", za::StringView{big.data(), big.size()});

        CHECK(sink.captured.find("[[ZANCLE ERROR]]: ") != za::String::nPos);
        CHECK(sink.captured.size() >= big.size());
    }
}


#if defined(ZA_SYSTEM_LINUX_OR_BSD) || defined(ZA_SYSTEM_MACOS)
namespace
{
////////////////////////////////////////////////////////////
// Run `fn` in a child process with the fatal-signal handlers installed, and
// return the signal that terminated it (`SIGALRM` if it hung)
[[nodiscard]] int terminationSignalOfChild(void (*fn)())
{
    const pid_t pid = ::fork();
    REQUIRE(pid != -1);

    if (pid == 0)
    {
        const rlimit noCoreDump{0u, 0u};
        (void)::setrlimit(RLIMIT_CORE, &noCoreDump);
        (void)::alarm(10u);

        // Keep the handler's message and stack trace out of the test output.
        (void)::dup2(::open("/dev/null", O_WRONLY), STDERR_FILENO);

        za::priv::installSignalErrHandler();
        fn();

        ::_exit(0);
    }

    int status = 0;
    REQUIRE(::waitpid(pid, &status, 0) == pid);
    REQUIRE(WIFSIGNALED(status));
    return WTERMSIG(status);
}
} // namespace


////////////////////////////////////////////////////////////
TEST_CASE("[System] priv::installSignalErrHandler")
{
    SECTION("The process terminates with the original signal")
    {
        CHECK(terminationSignalOfChild([] { std::raise(SIGFPE); }) == SIGFPE);
    }

    SECTION("A fatal signal raised while the err mutex is held terminates instead of hanging")
    {
        CHECK(terminationSignalOfChild([]
        {
            za::priv::setErrSink([](void*, const char*, za::SizeT) { std::raise(SIGSEGV); }, nullptr);
            za::priv::errMsg("crashes inside the sink");
        }) == SIGSEGV);
    }
}
#endif
