#include "StringifyStdStringUtil.hpp"
#include "StringifyStringViewUtil.hpp"
#include "StringifyZbStringUtil.hpp"
#include "TemporaryFile.hpp"
#include "Tst/Tst.hpp"

#include "Zancle/IO/IO.hpp"

#include "Zancle/IO/Path.hpp"

#include "Zancle/Fmt/FmtToString.hpp"

#include "Zancle/Scn/Scn.hpp"
#include "Zancle/Scn/ScnString.hpp"

#include "Zancle/Concurrency/Thread.hpp"

#include "Zancle/String/String.hpp"
#include "Zancle/String/StringView.hpp"
#include "Zancle/String/Utf8String.hpp"

#include "Zancle/Container/Vector.hpp"

#include "Zancle/Base/Macros.hpp"
#include "Zancle/Base/PtrDiffT.hpp"
#include "Zancle/Base/SizeT.hpp"

#include "Zancle/Trait/IsCopyAssignable.hpp"
#include "Zancle/Trait/IsCopyConstructible.hpp"
#include "Zancle/Trait/IsDefaultConstructible.hpp"
#include "Zancle/Trait/IsNothrowMoveAssignable.hpp"
#include "Zancle/Trait/IsNothrowMoveConstructible.hpp"

#include <string>

#ifdef ZA_SYSTEM_WINDOWS
    #include "Zancle/Base/WindowsHeader.hpp" // IWYU pragma: keep
#endif

#ifdef ZA_SYSTEM_LINUX
    #include "Zancle/IO/FileInputStream.hpp"

    #include <fcntl.h>
    #include <unistd.h>
#endif


using za::testing::TemporaryFile;


TEST_CASE("[System] za::OutFile and za::InFile")
{
    using namespace za::literals;

    SECTION("Type traits")
    {
        STATIC_CHECK(!ZA_IS_DEFAULT_CONSTRUCTIBLE(za::OutFile));
        STATIC_CHECK(!ZA_IS_COPY_CONSTRUCTIBLE(za::OutFile));
        STATIC_CHECK(!ZA_IS_COPY_ASSIGNABLE(za::OutFile));
        STATIC_CHECK(ZA_IS_NOTHROW_MOVE_CONSTRUCTIBLE(za::OutFile));
        STATIC_CHECK(ZA_IS_NOTHROW_MOVE_ASSIGNABLE(za::OutFile));

        STATIC_CHECK(!ZA_IS_DEFAULT_CONSTRUCTIBLE(za::InFile));
        STATIC_CHECK(!ZA_IS_COPY_CONSTRUCTIBLE(za::InFile));
        STATIC_CHECK(!ZA_IS_COPY_ASSIGNABLE(za::InFile));
        STATIC_CHECK(ZA_IS_NOTHROW_MOVE_CONSTRUCTIBLE(za::InFile));
        STATIC_CHECK(ZA_IS_NOTHROW_MOVE_ASSIGNABLE(za::InFile));
    }

    SECTION("openFromFile returns nullOpt on non-openable path")
    {
        // A clearly bogus path; the factory should report failure rather than
        // returning a half-constructed object.
        const auto opt = za::InFile::open(za::Path{"/this/path/does/not/exist__"}, za::FileOpenMode::bin);
        CHECK(!opt.hasValue());
    }

    SECTION("Write then read binary payload")
    {
        const TemporaryFile temporaryFile;

        {
            auto optOfs = za::OutFile::open(temporaryFile.getPath(), za::FileOpenMode::bin);
            REQUIRE(optOfs.hasValue());

            constexpr za::StringView payload = "Hello 42 world"_sv;
            CHECK(optOfs->write(payload.data(), payload.size()));
            CHECK(optOfs->flush());
            // Destructor closes when `optOfs` goes out of scope below.
        }

        {
            auto optIfs = za::InFile::open(temporaryFile.getPath(), za::FileOpenMode::bin);
            REQUIRE(optIfs.hasValue());

            char      buffer[14] = {};
            za::SizeT got        = 0;
            CHECK(optIfs->read(buffer, 14, got));
            CHECK(got == 14u);
            CHECK(za::StringView(buffer, 14) == "Hello 42 world"_sv);
        }
    }

    SECTION("OutFile tellPos and seekPos")
    {
        const TemporaryFile temporaryFile;

        auto optOfs = za::OutFile::open(temporaryFile.getPath());
        REQUIRE(optOfs.hasValue());
        CHECK(optOfs->write("abcdef", 6));

        za::PtrDiffT pos = 0;
        CHECK(optOfs->tellPos(pos));
        CHECK(pos == 6);

        CHECK(optOfs->seekPos(3));
        CHECK(optOfs->tellPos(pos));
        CHECK(pos == 3);

        CHECK(optOfs->write("XYZ", 3));
        CHECK(optOfs->tellPos(pos));
        CHECK(pos == 6);
        optOfs.reset(); // explicit close before reopening for read

        auto optIfs = za::InFile::open(temporaryFile.getPath(), za::FileOpenMode::bin);
        REQUIRE(optIfs.hasValue());
        char      buffer[7] = {};
        za::SizeT got       = 0;
        CHECK(optIfs->read(buffer, 6, got));
        CHECK(got == 6u);
        CHECK(za::StringView(buffer, 6) == "abcXYZ"_sv);
    }

    SECTION("OutFile opened with app and ate starts at the end of the file")
    {
        const TemporaryFile temporaryFile("0123456789");

        auto optOfs = za::OutFile::open(temporaryFile.getPath(),
                                        za::FileOpenMode::app | za::FileOpenMode::ate | za::FileOpenMode::bin);
        REQUIRE(optOfs.hasValue());

        za::PtrDiffT pos = 0;
        CHECK(optOfs->tellPos(pos));
        CHECK(pos == 10);

        CHECK(optOfs->write("abc", 3));
        CHECK(optOfs->tellPos(pos));
        CHECK(pos == 13);
        CHECK(optOfs->close());

        za::String contents;
        CHECK(za::readFromFile(temporaryFile.getPath(), contents));
        CHECK(contents == "0123456789abc");
    }

    SECTION("InFile seekPos and tellPos")
    {
        const TemporaryFile temporaryFile("Hello world");

        auto optIfs = za::InFile::open(temporaryFile.getPath(), za::FileOpenMode::bin);
        REQUIRE(optIfs.hasValue());

        za::PtrDiffT pos = -1;
        CHECK(optIfs->tellPos(pos));
        CHECK(pos == 0);

        CHECK(optIfs->seekPos(6));
        CHECK(optIfs->tellPos(pos));
        CHECK(pos == 6);

        char      buffer[6] = {};
        za::SizeT got       = 0;
        CHECK(optIfs->read(buffer, 5, got));
        CHECK(got == 5u);
        CHECK(za::StringView(buffer, 5) == "world"_sv);

        CHECK(optIfs->seekPos(0, za::SeekDir::beg));
        CHECK(optIfs->tellPos(pos));
        CHECK(pos == 0);

        CHECK(optIfs->seekPos(0, za::SeekDir::end));
        CHECK(optIfs->tellPos(pos));
        CHECK(pos == 11);
    }

    SECTION("InFile seekPos(cur) compensates for a live peek cache")
    {
        // Regression: after `peek()` the raw FILE* cursor is one byte
        // ahead of the logical cursor. `seekPos(N, cur)` must seek from
        // the *logical* position, not the raw FILE* position.
        const TemporaryFile temporaryFile("abcdef");

        auto optIfs = za::InFile::open(temporaryFile.getPath(), za::FileOpenMode::bin);
        REQUIRE(optIfs.hasValue());

        const auto peeked = optIfs->peek();
        REQUIRE(peeked.hasValue());
        CHECK(*peeked == 'a');

        // Logical cursor is at 0 (we peeked but didn't consume).
        // `seekPos(1, cur)` should land at logical position 1 -> next read 'b'.
        CHECK(optIfs->seekPos(1, za::SeekDir::cur));

        char      ch  = '\0';
        za::SizeT got = 0;
        CHECK(optIfs->read(&ch, 1, got));
        CHECK(got == 1u);
        CHECK(ch == 'b');
    }

    SECTION("InFile reports EOF after reading past the end")
    {
        const TemporaryFile temporaryFile("abc");

        auto optIfs = za::InFile::open(temporaryFile.getPath(), za::FileOpenMode::bin);
        REQUIRE(optIfs.hasValue());

        char      buffer[8] = {};
        za::SizeT got       = 0;

        // The read returns success with a short count -- EOF is normal,
        // not an error.
        CHECK(optIfs->read(buffer, 8, got));
        CHECK(got == 3u);
        CHECK(optIfs->isEOF());
    }

    SECTION("InFile open with FileOpenMode::ate seeks to end")
    {
        const TemporaryFile temporaryFile("abc");

        auto optIfs = za::InFile::open(temporaryFile.getPath(), za::FileOpenMode::bin | za::FileOpenMode::ate);
        REQUIRE(optIfs.hasValue());

        za::PtrDiffT pos = 0;
        CHECK(optIfs->tellPos(pos));
        CHECK(pos == 3);
    }

    SECTION("Move semantics")
    {
        const TemporaryFile temporaryFile("Hello world");

        SECTION("OutFile move constructor")
        {
            const TemporaryFile target;

            auto optMoved = za::OutFile::open(target.getPath());
            REQUIRE(optMoved.hasValue());

            za::OutFile ofs = ZA_MOVE(*optMoved);
            CHECK(ofs.write("moved", 5));
            // ofs's destructor closes when this scope ends.
            {
                za::OutFile temp = ZA_MOVE(ofs);
                (void)temp;
            }

            auto optIfs = za::InFile::open(target.getPath(), za::FileOpenMode::bin);
            REQUIRE(optIfs.hasValue());

            char      buffer[5] = {};
            za::SizeT got       = 0;
            CHECK(optIfs->read(buffer, 5, got));
            CHECK(got == 5u);
            CHECK(za::StringView(buffer, 5) == "moved"_sv);
        }

        SECTION("InFile move constructor")
        {
            auto optMoved = za::InFile::open(temporaryFile.getPath(), za::FileOpenMode::bin);
            REQUIRE(optMoved.hasValue());

            za::InFile ifs = ZA_MOVE(*optMoved);

            char      buffer[5] = {};
            za::SizeT got       = 0;
            CHECK(ifs.read(buffer, 5, got));
            CHECK(got == 5u);
            CHECK(za::StringView(buffer, 5) == "Hello"_sv);
        }
    }
}


TEST_CASE("[System] za::InFile peek/consume cache semantics")
{
    using namespace za::literals;

    const TemporaryFile temporaryFile("ABCD"_sv);

    SECTION("peek without consume is idempotent")
    {
        auto optFile = za::InFile::open(temporaryFile.getPath(), za::FileOpenMode::bin);
        REQUIRE(optFile.hasValue());

        CHECK(*optFile->peek() == 'A');
        CHECK(*optFile->peek() == 'A'); // Still 'A' -- cache hit, no advance.

        optFile->consume();
        CHECK(*optFile->peek() == 'B');
    }

    SECTION("peek + read delivers cached byte first")
    {
        auto optFile = za::InFile::open(temporaryFile.getPath(), za::FileOpenMode::bin);
        REQUIRE(optFile.hasValue());

        CHECK(*optFile->peek() == 'A');

        char      buf[4]{};
        za::SizeT got = 0u;
        CHECK(optFile->read(buf, 3, got));
        CHECK(got == 3u);
        CHECK(za::StringView(buf, 3) == "ABC"_sv);
    }

    SECTION("tellPos accounts for peeked-but-not-consumed byte")
    {
        auto optFile = za::InFile::open(temporaryFile.getPath(), za::FileOpenMode::bin);
        REQUIRE(optFile.hasValue());

        za::PtrDiffT pos = -1;
        CHECK(optFile->tellPos(pos));
        CHECK(pos == 0);

        CHECK(*optFile->peek() == 'A');
        CHECK(optFile->tellPos(pos));
        CHECK(pos == 0); // The peek must not advance the visible position.

        optFile->consume();
        CHECK(optFile->tellPos(pos));
        CHECK(pos == 1);
    }

    SECTION("seekPos drops the peek cache")
    {
        auto optFile = za::InFile::open(temporaryFile.getPath(), za::FileOpenMode::bin);
        REQUIRE(optFile.hasValue());

        CHECK(*optFile->peek() == 'A');
        CHECK(optFile->seekPos(2)); // jump to 'C'
        CHECK(*optFile->peek() == 'C');
    }

    SECTION("peek at EOF returns nullOpt")
    {
        auto optFile = za::InFile::open(temporaryFile.getPath(), za::FileOpenMode::bin);
        REQUIRE(optFile.hasValue());

        CHECK(optFile->seekPos(4));
        CHECK_FALSE(optFile->peek().hasValue());
        CHECK(optFile->isEOF());
    }
}


TEST_CASE("[System] za::InFile as za::ScnSource")
{
    using namespace za::literals;

    SECTION("scnReadLine over a multi-KiB file")
    {
        // Big enough to exercise the FILE* internal buffer transitioning
        // mid-line (stdio default buffer is typically 4-8 KiB).
        za::String          payload;
        constexpr za::SizeT longLineSize = 16u * 1024u;
        payload.reserve(longLineSize + 16u);
        for (za::SizeT i = 0u; i < longLineSize; ++i)
            payload.append('x');
        payload.append("\nshort\n");

        const TemporaryFile temporaryFile(payload.toStringView());

        auto optFile = za::InFile::open(temporaryFile.getPath(), za::FileOpenMode::bin);
        REQUIRE(optFile.hasValue());

        za::String line;
        CHECK(za::scnReadLine(*optFile, line));
        CHECK(line.size() == longLineSize);

        CHECK(za::scnReadLine(*optFile, line));
        CHECK(line == za::String{"short"});

        CHECK(!za::scnReadLine(*optFile, line));
        CHECK(za::scnAtEnd(*optFile));
    }

    SECTION("scn<int> / scn<String> from a file")
    {
        const TemporaryFile temporaryFile("42 hello\n3.14 world"_sv);

        auto optFile = za::InFile::open(temporaryFile.getPath(), za::FileOpenMode::bin);
        REQUIRE(optFile.hasValue());

        const auto v = za::scn<int>(*optFile);
        REQUIRE(v.hasValue());
        CHECK(*v == 42);

        const auto tok = za::scn<za::String>(*optFile);
        REQUIRE(tok.hasValue());
        CHECK(*tok == za::String{"hello"});
    }
}


TEST_CASE("[System] za::writeToFile and za::readFromFile")
{
    using namespace za::literals;

    SECTION("Round-trip")
    {
        const TemporaryFile temporaryFile;
        const za::Path&     path = temporaryFile.getPath();

        CHECK(za::writeToFile(path, "Hello world"_sv));

        za::String contents;
        CHECK(za::readFromFile(path, contents));
        CHECK(contents == "Hello world");
    }

    SECTION("Read empty file")
    {
        const TemporaryFile temporaryFile;
        const za::Path&     path = temporaryFile.getPath();

        CHECK(za::writeToFile(path, ""_sv));

        za::String contents = "stale";
        CHECK(za::readFromFile(path, contents));
        CHECK(contents.empty());
    }

    SECTION("Read missing file fails")
    {
        const TemporaryFile temporaryFile;
        // The file does not exist on disk yet.
        const za::Path& path = temporaryFile.getPath();

        za::String contents = "stale";
        CHECK(!za::readFromFile(path, contents));
        CHECK(contents.empty()); // left empty on failure
    }

    SECTION("Binary content with embedded NULs and high bytes is preserved")
    {
        // The native fast path goes through a single buffered read, so make sure
        // it doesn't truncate at NUL or mangle non-ASCII bytes.
        const char           raw[] = {'a', '\0', 'b', '\xff', '\x01', '\x80', 'z'};
        const za::StringView payload(raw, sizeof(raw));

        const TemporaryFile temporaryFile;
        const za::Path&     path = temporaryFile.getPath();

        CHECK(za::writeToFile(path, payload));

        za::String contents;
        CHECK(za::readFromFile(path, contents));
        CHECK(contents.size() == sizeof(raw));
        CHECK(za::StringView(contents.data(), contents.size()) == payload);
    }

    SECTION("Large file (multiple MiB) round-trips byte-exactly")
    {
        // Sized to comfortably exceed any plausible internal buffer in the
        // fallback iostream path (typically 4-8 KiB) and force the native paths
        // to issue more than one read/ReadFile call's worth of work.
        constexpr za::SizeT bytes = 4u * 1024u * 1024u + 17u; // 4 MiB + odd tail

        std::string payload;
        payload.resize(bytes);

        // Deterministic but non-trivial content; covers all 256 byte values.
        za::SizeT seed = 0x12'34'56'78u;
        for (za::SizeT i = 0; i < bytes; ++i)
        {
            seed       = seed * 1'103'515'245u + 12'345u;
            payload[i] = static_cast<char>(seed >> 16);
        }

        const TemporaryFile temporaryFile;
        const za::Path&     path = temporaryFile.getPath();

        CHECK(za::writeToFile(path, za::StringView(payload.data(), payload.size())));

        za::String contents;
        CHECK(za::readFromFile(path, contents));
        REQUIRE(contents.size() == payload.size());
        CHECK(za::StringView(contents.data(), contents.size()) == za::StringView(payload.data(), payload.size()));
    }

    SECTION("Read overwrites pre-existing content in target")
    {
        const TemporaryFile temporaryFile;
        const za::Path&     path = temporaryFile.getPath();

        CHECK(za::writeToFile(path, "short"_sv));

        za::String contents = "this is a much longer pre-existing string that should be overwritten";
        CHECK(za::readFromFile(path, contents));
        CHECK(contents == "short");
    }

    SECTION("Round-trip into za::String")
    {
        const TemporaryFile temporaryFile;
        const za::Path&     path = temporaryFile.getPath();

        CHECK(za::writeToFile(path, "Hello za::String"_sv));

        za::String contents;
        CHECK(za::readFromFile(path, contents));
        CHECK(contents == za::String{"Hello za::String"});
    }

    SECTION("Read empty file into za::String")
    {
        const TemporaryFile temporaryFile;
        const za::Path&     path = temporaryFile.getPath();

        CHECK(za::writeToFile(path, ""_sv));

        za::String contents{"stale"};
        CHECK(za::readFromFile(path, contents));
        CHECK(contents.empty());
    }

    SECTION("Read missing file into za::String fails")
    {
        const TemporaryFile temporaryFile;
        // File never created.
        const za::Path& path = temporaryFile.getPath();

        za::String contents;
        CHECK(!za::readFromFile(path, contents));
    }

    SECTION("Round-trip into za::Vector<char>")
    {
        const TemporaryFile temporaryFile;
        const za::Path&     path = temporaryFile.getPath();

        CHECK(za::writeToFile(path, "Hello vector"_sv));

        za::Vector<char> contents;
        CHECK(za::readFromFile(path, contents));
        REQUIRE(contents.size() == 12u);
        CHECK(za::StringView(contents.data(), contents.size()) == "Hello vector"_sv);
    }

    SECTION("Read empty file into za::Vector<char>")
    {
        const TemporaryFile temporaryFile;
        const za::Path&     path = temporaryFile.getPath();

        CHECK(za::writeToFile(path, ""_sv));

        za::Vector<char> contents;
        // Pre-populate to verify that an empty read clears existing content.
        contents.pushBack('x');
        contents.pushBack('y');
        CHECK(za::readFromFile(path, contents));
        CHECK(contents.empty());
    }

    SECTION("Read missing file into za::Vector<char> fails")
    {
        const TemporaryFile temporaryFile;
        const za::Path&     path = temporaryFile.getPath();

        za::Vector<char> contents;
        CHECK(!za::readFromFile(path, contents));
    }

    SECTION("Read into za::Vector<char> reuses capacity across calls")
    {
        // Two reads into the same Vector: the second (smaller) read should not
        // grow capacity, and the first's allocation should already be amortized.
        const TemporaryFile temporaryFile1;
        const TemporaryFile temporaryFile2;
        const za::Path&     path1 = temporaryFile1.getPath();
        const za::Path&     path2 = temporaryFile2.getPath();

        // Make file1 large enough to definitely allocate, file2 strictly smaller.
        std::string big(1024u, 'A');
        CHECK(za::writeToFile(path1, za::StringView{big.data(), big.size()}));
        CHECK(za::writeToFile(path2, "small"_sv));

        za::Vector<char> buffer;
        CHECK(za::readFromFile(path1, buffer));
        const auto capacityAfterFirst = buffer.capacity();
        REQUIRE(buffer.size() == 1024u);

        CHECK(za::readFromFile(path2, buffer));
        CHECK(buffer.size() == 5u);
        CHECK(za::StringView(buffer.data(), buffer.size()) == "small"_sv);
        // The smaller read must NOT shrink or re-grow capacity.
        CHECK(buffer.capacity() == capacityAfterFirst);
    }

    SECTION("Read into za::Vector<char> overwrites pre-existing content")
    {
        const TemporaryFile temporaryFile;
        const za::Path&     path = temporaryFile.getPath();

        CHECK(za::writeToFile(path, "abc"_sv));

        za::Vector<char> buffer;
        for (char c : {'X', 'Y', 'Z', 'W', 'V'})
            buffer.pushBack(c);

        CHECK(za::readFromFile(path, buffer));
        CHECK(buffer.size() == 3u);
        CHECK(za::StringView(buffer.data(), buffer.size()) == "abc"_sv);
    }

    SECTION("Binary content with embedded NULs round-trips through za::Vector<char>")
    {
        const char           raw[] = {'a', '\0', 'b', '\xff', '\x01', '\x80', 'z'};
        const za::StringView payload(raw, sizeof(raw));

        const TemporaryFile temporaryFile;
        const za::Path&     path = temporaryFile.getPath();

        CHECK(za::writeToFile(path, payload));

        za::Vector<char> contents;
        CHECK(za::readFromFile(path, contents));
        REQUIRE(contents.size() == sizeof(raw));
        CHECK(za::StringView(contents.data(), contents.size()) == payload);
    }

    SECTION("Every kind of string is a file name")
    {
        const TemporaryFile temporaryFile;
        const auto          string = temporaryFile.getPath().to<std::string>();

        CHECK(za::writeToFile(string.c_str(), "contents")); // used to be ambiguous

        const auto check = [](const auto& filename)
        {
            za::String contents;
            CHECK(za::readFromFile(filename, contents));
            CHECK(contents == "contents");

            za::Vector<char> bytes;
            CHECK(za::readFromFile(filename, bytes));
            CHECK(za::appendFromFile(filename, bytes));
            CHECK(za::StringView{bytes} == "contentscontents"_sv);
        };

        check(string.c_str());
        check(string);
        check(temporaryFile.getPath().to<std::wstring>());
        check(za::StringView{string});
        check(za::String{string});
        check(za::Utf8String{za::String{string}});
    }

    SECTION("The file name can be stored in the target")
    {
        const TemporaryFile temporaryFile("contents");

        auto contents = temporaryFile.getPath().to<za::String>();
        CHECK(za::readFromFile(contents, contents));
        CHECK(contents == "contents");
    }
}


TEST_CASE("[System] za::appendFromFile")
{
    using namespace za::literals;

    SECTION("Append into empty target equals readFromFile")
    {
        const TemporaryFile temporaryFile;
        const za::Path&     path = temporaryFile.getPath();

        CHECK(za::writeToFile(path, "alpha"_sv));

        za::Vector<char> contents;
        CHECK(za::appendFromFile(path, contents));
        REQUIRE(contents.size() == 5u);
        CHECK(za::StringView(contents.data(), contents.size()) == "alpha"_sv);
    }

    SECTION("Append preserves existing content")
    {
        const TemporaryFile temporaryFile;
        const za::Path&     path = temporaryFile.getPath();

        CHECK(za::writeToFile(path, "world"_sv));

        za::Vector<char> contents;
        for (char c : {'h', 'e', 'l', 'l', 'o', ' '})
            contents.pushBack(c);

        CHECK(za::appendFromFile(path, contents));
        REQUIRE(contents.size() == 11u);
        CHECK(za::StringView(contents.data(), contents.size()) == "hello world"_sv);
    }

    SECTION("Multiple successive appends concatenate cleanly")
    {
        const TemporaryFile temporaryFile1;
        const TemporaryFile temporaryFile2;
        const TemporaryFile temporaryFile3;

        CHECK(za::writeToFile(temporaryFile1.getPath(), "foo"_sv));
        CHECK(za::writeToFile(temporaryFile2.getPath(), "bar"_sv));
        CHECK(za::writeToFile(temporaryFile3.getPath(), "baz"_sv));

        za::Vector<char> contents;
        CHECK(za::appendFromFile(temporaryFile1.getPath(), contents));
        CHECK(za::appendFromFile(temporaryFile2.getPath(), contents));
        CHECK(za::appendFromFile(temporaryFile3.getPath(), contents));

        REQUIRE(contents.size() == 9u);
        CHECK(za::StringView(contents.data(), contents.size()) == "foobarbaz"_sv);
    }

    SECTION("Append from empty file leaves target unchanged")
    {
        const TemporaryFile temporaryFile;
        const za::Path&     path = temporaryFile.getPath();

        CHECK(za::writeToFile(path, ""_sv));

        za::Vector<char> contents;
        for (char c : {'k', 'e', 'e', 'p'})
            contents.pushBack(c);

        CHECK(za::appendFromFile(path, contents));
        REQUIRE(contents.size() == 4u);
        CHECK(za::StringView(contents.data(), contents.size()) == "keep"_sv);
    }

    SECTION("Append from missing file fails and does not touch target")
    {
        const TemporaryFile temporaryFile;
        const za::Path&     path = temporaryFile.getPath();

        za::Vector<char> contents;
        for (char c : {'i', 'n', 't', 'a', 'c', 't'})
            contents.pushBack(c);

        CHECK(!za::appendFromFile(path, contents));
        REQUIRE(contents.size() == 6u);
        CHECK(za::StringView(contents.data(), contents.size()) == "intact"_sv);
    }
}


TEST_CASE("[System] za::getThreadLocalScratchCharBuffer")
{
    using namespace za::literals;

    SECTION("Returns the same reference on repeated calls (same thread)")
    {
        za::Vector<char>& a = za::getThreadLocalScratchCharBuffer();
        za::Vector<char>& b = za::getThreadLocalScratchCharBuffer();
        CHECK(&a == &b);
    }

    SECTION("Buffer is usable as a readFromFile target")
    {
        const TemporaryFile temporaryFile;
        const za::Path&     path = temporaryFile.getPath();

        CHECK(za::writeToFile(path, "scratch payload"_sv));

        za::Vector<char>& scratch = za::getThreadLocalScratchCharBuffer();
        CHECK(za::readFromFile(path, scratch));
        CHECK(za::StringView(scratch.data(), scratch.size()) == "scratch payload"_sv);
    }

    SECTION("Capacity is preserved across reads on the same thread")
    {
        // Successive smaller reads must reuse the buffer that the first read
        // grew, since this is the whole point of the scratch.
        const TemporaryFile temporaryFile;
        const za::Path&     path = temporaryFile.getPath();

        std::string big(2048u, 'q');
        CHECK(za::writeToFile(path, za::StringView{big.data(), big.size()}));

        za::Vector<char>& scratch = za::getThreadLocalScratchCharBuffer();
        CHECK(za::readFromFile(path, scratch));
        const auto capacityAfterBig = scratch.capacity();
        REQUIRE(capacityAfterBig >= 2048u);

        CHECK(za::writeToFile(path, "tiny"_sv));
        CHECK(za::readFromFile(path, scratch));
        CHECK(scratch.size() == 4u);
        CHECK(scratch.capacity() == capacityAfterBig); // not shrunk, not regrown
    }
}


TEST_CASE("[System] za::FileOpenMode")
{
    SECTION("Bitwise operations")
    {
        constexpr auto combined = za::FileOpenMode::in | za::FileOpenMode::bin;
        STATIC_CHECK((combined & za::FileOpenMode::in) == za::FileOpenMode::in);
        STATIC_CHECK((combined & za::FileOpenMode::bin) == za::FileOpenMode::bin);
        STATIC_CHECK((combined & za::FileOpenMode::out) == za::FileOpenMode::none);
    }
}


namespace
{
namespace IOReviewTest // for unity builds
{
////////////////////////////////////////////////////////////
[[nodiscard]] za::SizeT countEntries(const za::Path& directory)
{
    za::SizeT count = 0u;
    (void)directory.forEachEntry([&](const za::Path&) { ++count; });
    return count;
}


////////////////////////////////////////////////////////////
/// \brief RAII temporary directory for tests
///
class TemporaryDirectory
{
public:
    explicit TemporaryDirectory() : m_path(za::testing::getTemporaryFilePath())
    {
        [[maybe_unused]] const bool created = m_path.createLeafDirectory();
        ZA_ASSERT(created && "Failed to create temporary directory");
    }

    ~TemporaryDirectory()
    {
        (void)m_path.forEachEntry([](const za::Path& entry) { (void)entry.removeFromDisk(); });
        (void)m_path.removeFromDisk();
    }

    TemporaryDirectory(const TemporaryDirectory&)            = delete;
    TemporaryDirectory& operator=(const TemporaryDirectory&) = delete;

    [[nodiscard]] const za::Path& getPath() const
    {
        return m_path;
    }

private:
    za::Path m_path;
};

} // namespace IOReviewTest
} // namespace


TEST_CASE("[System] za::writeToFile atomicity")
{
    using namespace za::literals;
    using IOReviewTest::countEntries;

    SECTION("Replaces existing contents and leaves no temporary file behind")
    {
        const IOReviewTest::TemporaryDirectory directory;
        const za::Path                         path = directory.getPath() / za::Path{"file.txt"};

        CHECK(za::writeToFile(path, "old contents, longer than the new ones"_sv));
        CHECK(za::writeToFile(path, "new"_sv));

        za::String contents;
        CHECK(za::readFromFile(path, contents));
        CHECK(contents == "new");

        CHECK(countEntries(directory.getPath()) == 1u);
    }

    SECTION("Fails in a missing directory, leaving nothing behind")
    {
        const za::Path path = za::testing::getTemporaryFilePath() / za::Path{"file.txt"};

        CHECK(!za::writeToFile(path, "data"_sv));
        CHECK(!path.exists());
    }

    SECTION("Fails if the target is a directory, which is left untouched")
    {
        const IOReviewTest::TemporaryDirectory directory;
        const za::Path                         target = directory.getPath() / za::Path{"target"};

        REQUIRE(target.createLeafDirectory());

        CHECK(!za::writeToFile(target, "data"_sv));
        CHECK(target.isDirectory());
        CHECK(countEntries(directory.getPath()) == 1u);
    }

    SECTION("Accepts a file name of the maximum length")
    {
        // The name of the temporary file used to be even longer
        const IOReviewTest::TemporaryDirectory directory;

#ifdef ZA_SYSTEM_WINDOWS
        const za::Path root = za::Path{L"\\\\?\\"} + directory.getPath(); // lifts the `MAX_PATH` limit
#else
        const za::Path root = directory.getPath();
#endif

        const za::Path path = root / za::Path{za::String(255u, 'n')};

        CHECK(za::writeToFile(path, "old"_sv));
        CHECK(za::writeToFile(path, "new"_sv));

        za::String contents;
        CHECK(za::readFromFile(path, contents));
        CHECK(contents == "new");

        CHECK(countEntries(root) == 1u);
        CHECK(path.removeFromDisk());
    }

#ifdef ZA_SYSTEM_WINDOWS
    SECTION("Accepts a short file name in a directory with a path of the maximum length")
    {
        constexpr za::SizeT maxDirectoryLength = 247u; // `MAX_PATH`, minus an 8.3 file name and the terminator

        const IOReviewTest::TemporaryDirectory parent;
        const za::SizeT                        parentLength = parent.getPath().to<std::wstring>().size();

        const za::Path directory = parent.getPath() / za::Path{za::String(maxDirectoryLength - parentLength - 1u, 'd')};
        REQUIRE(directory.createLeafDirectory());

        const za::Path path = directory / za::Path{"a"};
        CHECK(za::writeToFile(path, "contents"_sv));

        za::String contents;
        CHECK(za::readFromFile(path, contents));
        CHECK(contents == "contents");

        CHECK(path.removeFromDisk());
    }
#endif

    SECTION("Concurrent writers never mix their contents")
    {
        // Each call writes its own temporary file, so the last rename wins with a complete payload
        const IOReviewTest::TemporaryDirectory directory;
        const za::Path                         path = directory.getPath() / za::Path{"shared.txt"};

        const za::String longPayload(1024u * 1024u, 'A');
        const za::String shortPayload(64u * 1024u, 'B');

        for (int round = 0; round < 50; ++round)
        {
            bool longOk  = false;
            bool shortOk = false;

            za::Thread longWriter{[&] { longOk = za::writeToFile(path, longPayload); }};
            za::Thread shortWriter{[&] { shortOk = za::writeToFile(path, shortPayload); }};

            longWriter.join();
            shortWriter.join();

            CHECK(longOk);
            CHECK(shortOk);

            za::String contents;
            REQUIRE(za::readFromFile(path, contents));
            CHECK((contents == longPayload || contents == shortPayload));
        }

        CHECK(countEntries(directory.getPath()) == 1u);
    }

#ifdef ZA_SYSTEM_LINUX
    SECTION("A symbolic link at the temporary name is not followed")
    {
        const IOReviewTest::TemporaryDirectory directory;
        const za::Path                         victim = directory.getPath() / za::Path{"victim.txt"};
        const za::Path                         target = directory.getPath() / za::Path{"target.cfg"};

        REQUIRE(za::writeToFile(victim, "victim"_sv));

        // Take the names of the next files, however many this process has written before
        for (unsigned int i = 0u; i < 5000u; ++i)
        {
            const unsigned int id   = static_cast<unsigned int>(::getpid()) * 0x9E'37'79'B1u + i;
            const za::Path     link = directory.getPath() / za::fmtToString(".za{:x}", id);
            REQUIRE(::symlink(victim.c_str(), link.c_str()) == 0);
        }

        CHECK(!za::writeToFile(target, "new"_sv)); // it gives up after 100 names that are taken
        CHECK(!target.exists());

        za::String contents;
        CHECK(za::readFromFile(victim, contents));
        CHECK(contents == "victim");
    }
#endif
}


TEST_CASE("[System] za::OutFile::close")
{
    const TemporaryFile temporaryFile;

    auto optFile = za::OutFile::open(temporaryFile.getPath(), za::FileOpenMode::bin);
    REQUIRE(optFile.hasValue());

    CHECK(optFile->write("abc", 3u));
    CHECK(optFile->close());

    // Closed: every operation fails, and closing again is an error too
    za::PtrDiffT position = 0;
    CHECK(!optFile->write("def", 3u));
    CHECK(!optFile->flush());
    CHECK(!optFile->seekPos(0));
    CHECK(!optFile->tellPos(position));
    CHECK(!optFile->close());

    za::String contents;
    CHECK(za::readFromFile(temporaryFile.getPath(), contents));
    CHECK(contents == "abc");
}


TEST_CASE("[System] za::readFromFile failures")
{
    const IOReviewTest::TemporaryDirectory directory; // reading a directory fails (on open or on read)

    SECTION("za::String target is left empty")
    {
        za::String contents = "stale";
        CHECK(!za::readFromFile(directory.getPath(), contents));
        CHECK(contents.empty());
    }

    SECTION("za::Vector<char> target is left empty")
    {
        za::Vector<char> contents;
        for (const char c : {'s', 't', 'a', 'l', 'e'})
            contents.pushBack(c);

        CHECK(!za::readFromFile(directory.getPath(), contents));
        CHECK(contents.empty());
    }

    SECTION("appendFromFile leaves the target unchanged")
    {
        za::Vector<char> contents;
        for (const char c : {'k', 'e', 'e', 'p'})
            contents.pushBack(c);

        CHECK(!za::appendFromFile(directory.getPath(), contents));
        REQUIRE(contents.size() == 4u);
        CHECK(za::StringView(contents.data(), contents.size()) == za::StringView{"keep"});
    }
}


TEST_CASE("[System] za::readFromFile while the file is open for writing")
{
    // On Windows, reading used to fail with a sharing violation
    const TemporaryFile temporaryFile;

    auto optFile = za::OutFile::open(temporaryFile.getPath(), za::FileOpenMode::bin);
    REQUIRE(optFile.hasValue());
    CHECK(optFile->write("in progress", 11u));
    CHECK(optFile->flush());

    za::String contents;
    CHECK(za::readFromFile(temporaryFile.getPath(), contents));
    CHECK(contents == "in progress");
}


TEST_CASE("[System] za::OutFile and za::InFile positions beyond 4 GiB")
{
    if constexpr (sizeof(za::PtrDiffT) >= 8u)
    {
        // Seeking past the end does not grow the file until something is written
        constexpr auto largePosition = static_cast<za::PtrDiffT>(5'000'000'000ll);

        const TemporaryFile temporaryFile("Hello world");

        {
            auto optFile = za::InFile::open(temporaryFile.getPath(), za::FileOpenMode::bin);
            REQUIRE(optFile.hasValue());

            za::PtrDiffT position = 0;
            CHECK(optFile->seekPos(largePosition));
            CHECK(optFile->tellPos(position));
            CHECK(position == largePosition);

            CHECK(optFile->seekPos(-largePosition, za::SeekDir::cur));
            CHECK(optFile->tellPos(position));
            CHECK(position == 0);
        }

        {
            auto optFile = za::OutFile::open(temporaryFile.getPath(), za::FileOpenMode::bin);
            REQUIRE(optFile.hasValue());

            za::PtrDiffT position = 0;
            CHECK(optFile->seekPos(largePosition));
            CHECK(optFile->tellPos(position));
            CHECK(position == largePosition);
        }
    }
}


TEST_CASE("[System] File names are UTF-8 in every API")
{
    using namespace za::literals;

    // "zancle-é-ń-🐌-<pid>.txt", in UTF-8
    const auto tempDirectory = za::Path::getTempDirectory();
    REQUIRE(tempDirectory.hasValue());

    const za::String name = za::fmtToString("zancle-\xc3\xa9-\xc5\x84-\xf0\x9f\x90\x8c-{}.txt",
                                            za::testing::getProcessUniqueId());

    const za::Path   path     = *tempDirectory / za::Path{name};
    const za::String fullName = path.to<za::String>();

    // Written through a `StringView` name, read back through every other kind of name
    REQUIRE(za::writeToFile(za::StringView{fullName}, "unicode"_sv));

    za::String contents;
    CHECK(za::readFromFile(path, contents));
    CHECK(contents == "unicode");

    CHECK(za::readFromFile(za::StringView{fullName}, contents));
    CHECK(contents == "unicode");

    // The same name, from UTF-32
    std::u32string utf32Name = U"zancle-\u00E9-\u0144-\U0001F40C-";
    for (const char c : za::fmtToString("{}.txt", za::testing::getProcessUniqueId()))
        utf32Name += static_cast<char32_t>(c);

    CHECK(path.getFilename() == za::Path{utf32Name});

    auto optFile = za::InFile::open(za::Path{fullName}, za::FileOpenMode::bin);
    CHECK(optFile.hasValue());
    optFile.reset();

    CHECK(path.removeFromDisk());
}


#ifdef ZA_SYSTEM_WINDOWS
TEST_CASE("[System] za::readFromFile of a named pipe")
{
    // More than the pipe and one read chunk can hold
    std::string payload;
    for (int i = 0; i < 10'000; ++i)
        payload += static_cast<char>('a' + i % 26);

    const std::string name = "\\\\.\\pipe\\zancle-test-" + std::to_string(za::testing::getProcessUniqueId());

    // Read the pipe with `read` while another thread writes `payload` to it
    const auto readPipe = [&](auto&& read)
    {
        const ::HANDLE pipe = ::CreateNamedPipeA(name.c_str(),
                                                 PIPE_ACCESS_OUTBOUND | FILE_FLAG_FIRST_PIPE_INSTANCE,
                                                 PIPE_TYPE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
                                                 1u,
                                                 1024u,
                                                 1024u,
                                                 0u,
                                                 nullptr);
        REQUIRE(pipe != INVALID_HANDLE_VALUE);

        za::Thread writer{[&]
        {
            ::DWORD written = 0u;
            (void)::ConnectNamedPipe(pipe, nullptr); // fails harmlessly if the reader is already connected
            (void)::WriteFile(pipe, payload.data(), static_cast<::DWORD>(payload.size()), &written, nullptr);
            ::CloseHandle(pipe);
        }};

        CHECK(read());
        writer.join();
    };

    za::String string;
    readPipe([&] { return za::readFromFile(za::StringView{name}, string); });
    CHECK(za::StringView{string} == za::StringView{payload});

    za::Vector<char> vector;
    vector.pushBack('>');
    readPipe([&] { return za::appendFromFile(za::Path{name}, vector); });
    CHECK(za::StringView{vector} == za::StringView{">" + payload});
}
#endif


#ifdef ZA_SYSTEM_LINUX
TEST_CASE("[System] za::readFromFile of files whose size is not known up front")
{
    using namespace za::literals;

    SECTION("/proc file (reported size 0)")
    {
        za::String contents;
        CHECK(za::readFromFile(za::Path{"/proc/self/status"}, contents));
        CHECK(za::StringView{contents}.startsWith("Name:"_sv));
    }

    SECTION("sysfs file (reported size 4096, shorter contents)")
    {
        const za::Path path{"/sys/devices/system/cpu/online"};

        if (path.exists())
        {
            za::Vector<char> contents;
            CHECK(za::readFromFile(path, contents));
            CHECK(!contents.empty());
            CHECK(contents.size() < 4096u);
        }
    }

    SECTION("Pipes holding more than one read chunk")
    {
        std::string payload;
        for (int i = 0; i < 10'000; ++i)
            payload += static_cast<char>('a' + i % 26);

        // `/dev/fd` path of a pipe holding `payload`, which fits in the pipe buffer (64 KiB), so nothing blocks
        int        fds[2]{};
        const auto makeFilledPipe = [&]
        {
            REQUIRE(::pipe(fds) == 0);
            REQUIRE(::write(fds[1], payload.data(), payload.size()) == static_cast<::ssize_t>(payload.size()));
            ::close(fds[1]);
            return za::Path{"/dev/fd/" + std::to_string(fds[0])};
        };

        za::String string;
        CHECK(za::readFromFile(makeFilledPipe(), string));
        CHECK(za::StringView{string} == za::StringView{payload});
        ::close(fds[0]);

        za::Vector<char> vector;
        vector.pushBack('>');
        CHECK(za::appendFromFile(makeFilledPipe(), vector));
        CHECK(za::StringView{vector} == za::StringView{">" + payload});
        ::close(fds[0]);
    }
}


TEST_CASE("[System] Files are opened with close-on-exec")
{
    const TemporaryFile temporaryFile("data");
    const za::Path&     path = temporaryFile.getPath();

    // `open` returns the lowest free descriptor, so each file below gets `fd`
    const int fd = ::dup(STDERR_FILENO);
    ::close(fd);

    {
        auto optFile = za::OutFile::open(path, za::FileOpenMode::bin | za::FileOpenMode::app);
        REQUIRE(optFile.hasValue());
        CHECK(::fcntl(fd, F_GETFD) == FD_CLOEXEC);
    }

    {
        auto optFile = za::InFile::open(path, za::FileOpenMode::bin);
        REQUIRE(optFile.hasValue());
        CHECK(::fcntl(fd, F_GETFD) == FD_CLOEXEC);
    }

    {
        auto optStream = za::FileInputStream::open(path);
        REQUIRE(optStream.hasValue());
        CHECK(::fcntl(fd, F_GETFD) == FD_CLOEXEC);
    }
}
#endif

TEST_CASE("[System] A rejected absolute seek preserves a peeked byte")
{
    auto file = za::InFile::open("CMakeLists.txt", za::FileOpenMode::bin);
    REQUIRE(file.hasValue());
    const auto first = file->peek();
    REQUIRE(first.hasValue());
    CHECK(!file->seekPos(-1));
    CHECK(file->peek() == first);
    za::PtrDiffT pos{};
    REQUIRE(file->tellPos(pos));
    CHECK(pos == 0);
}
