// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md

#ifdef ZA_ENABLE_LIFETIME_TRACKING

    ////////////////////////////////////////////////////////////
    // Headers
    ////////////////////////////////////////////////////////////
    #include "Zancle/Lifetime/LifetimeDependee.hpp"

    #include "Zancle/Err/Err.hpp"

    #include "Zancle/Concurrency/Atomic.hpp"

    #include "Zancle/String/String.hpp"

    #include "Zancle/Base/Abort.hpp"
    #include "Zancle/Base/Assert.hpp"
    #include "Zancle/Base/SizeT.hpp"
    #include "Zancle/Base/Strcmp.hpp"


namespace
{
constinit za::Atomic<bool>        lifetimeTrackingFatalErrorTriggered{false};
constinit za::Atomic<const char*> lifetimeTrackingTestingDependeeName{nullptr};

} // namespace


namespace za::priv
{
////////////////////////////////////////////////////////////
LifetimeDependee::TestingModeGuard::TestingModeGuard(const char* const dependeeName)
{
    lifetimeTrackingTestingDependeeName.storeSeqCst(dependeeName);
}


////////////////////////////////////////////////////////////
LifetimeDependee::TestingModeGuard::~TestingModeGuard()
{
    lifetimeTrackingFatalErrorTriggered.storeSeqCst(false);
    lifetimeTrackingTestingDependeeName.storeSeqCst(nullptr);
}


////////////////////////////////////////////////////////////
bool LifetimeDependee::TestingModeGuard::fatalErrorTriggered(const char* const dependeeName)
{
    return lifetimeTrackingFatalErrorTriggered.loadSeqCst() &&
           ZA_STRCMP(lifetimeTrackingTestingDependeeName.loadSeqCst(), dependeeName) == 0;
}


////////////////////////////////////////////////////////////
LifetimeDependee::LifetimeDependee(const char* dependeeName, const char* dependantName) :
    m_dependeeName(dependeeName),
    m_dependantName(dependantName)
{
}


////////////////////////////////////////////////////////////
LifetimeDependee::LifetimeDependee(const LifetimeDependee& rhs) noexcept :
    LifetimeDependee(rhs.m_dependeeName, rhs.m_dependantName)
{
}


////////////////////////////////////////////////////////////
LifetimeDependee::~LifetimeDependee()
{
    if (__atomic_load_n(&m_dependantCount, __ATOMIC_RELAXED) == 0u)
        return;

    // Names are C++ identifiers: ASCII lowercasing is enough
    const auto toLowerStr = [](za::String s)
    {
        for (char& c : s)
            if (c >= 'A' && c <= 'Z')
                c = static_cast<char>(c - 'A' + 'a');

        return s;
    };

    // Underline for `s`, following a `^` marking its first character
    const auto toTildes = [](const za::String& s)
    {
        za::String result;

        for (za::SizeT i = 1u; i < s.size(); ++i)
            result += '~';

        return result;
    };

    const auto dependeeNameLower  = toLowerStr(m_dependeeName);
    const auto dependantNameLower = toLowerStr(m_dependantName);

    // Only errors for the guarded dependee type are recorded, others are still fatal
    const char* const testingDependeeName = lifetimeTrackingTestingDependeeName.loadSeqCst();
    if (testingDependeeName != nullptr && ZA_STRCMP(testingDependeeName, m_dependeeName) == 0)
    {
        za::priv::
            errMsg("LIFETIME TEST GUARD ERROR: a {} object was destroyed while existing {} objects depended on it.",
                   dependeeNameLower,
                   dependantNameLower);

        lifetimeTrackingFatalErrorTriggered.storeSeqCst(true);
        return;
    }

    {
        ErrMsgScope scope; // a single message, followed by a stack trace

        scope.fmt("FATAL ERROR: a {} object was destroyed while existing {} objects depended on it.\n\n",
                  dependeeNameLower,
                  dependantNameLower);

        scope.fmt(
            "Please ensure that every {} object outlives all of the {} objects associated with it, otherwise those "
            "{}s will try to access the memory of the destroyed {}, causing undefined behavior (e.g., crashes, "
            "segfaults, or unexpected run-time behavior).\n\n",
            dependeeNameLower,
            dependantNameLower,
            dependantNameLower,
            dependeeNameLower);

        scope.fmt(
            "One of the ways this issue can occur is when a {} object is created as a local variable in a function "
            "and passed to a {} object. When the function has finished executing, the local {} object will be "
            "destroyed, and the {} object associated with it will now be referring to invalid memory. Example:\n\n",
            dependeeNameLower,
            dependantNameLower,
            dependeeNameLower,
            dependantNameLower);

        // clang-format off
        scope.fmt("    za::{} create{}()\n    {{\n        za::{} {}(/* ... */);\n        za::{} {}({}, /* ... */);\n        \n        return {};\n        //     ^{}\n        // ERROR: `{}` will be destroyed right after\n        //        `{}` is returned from the function!\n    }}\n\n", m_dependantName, m_dependantName, m_dependeeName, dependeeNameLower, m_dependantName, dependantNameLower, dependeeNameLower, dependantNameLower, toTildes(dependantNameLower), dependeeNameLower, dependantNameLower);
        // clang-format on

        scope.fmt(
            "Another possible cause of this error is storing both a {} and a {} together in a data structure (e.g., "
            "`class`, `struct`, container, pair, etc...), and then moving that data structure (i.e., returning it "
            "from a function, or using `std::move`) -- the internal references between the {} and {} will not be "
            "updated, resulting in the same lifetime issue.\n\n",
            dependeeNameLower,
            dependantNameLower,
            dependeeNameLower,
            dependantNameLower);

        scope.fmt(
            "In general, make sure that all your {} objects are destroyed *after* all the {} objects depending on "
            "them to avoid these sort of issues.",
            dependeeNameLower,
            dependantNameLower);
    }

    za::abort();
}


////////////////////////////////////////////////////////////
void LifetimeDependee::addDependant()
{
    __atomic_fetch_add(&m_dependantCount, 1u, __ATOMIC_RELAXED);
}


////////////////////////////////////////////////////////////
void LifetimeDependee::subDependant()
{
    ZA_ASSERT(__atomic_load_n(&m_dependantCount, __ATOMIC_RELAXED) > 0u);
    __atomic_fetch_sub(&m_dependantCount, 1u, __ATOMIC_RELAXED);
}

} // namespace za::priv

#endif // ZA_ENABLE_LIFETIME_TRACKING
