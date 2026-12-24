#include "StringifyPathUtil.hpp"
#include "StringifyStringViewUtil.hpp"
#include "StringifyZbStringUtil.hpp"
#include "TemporaryFile.hpp"
#include "Tst/Tst.hpp"

#include "Zancle/Network/Ftp.hpp"

#include "Zancle/Network/IpAddress.hpp"
#include "Zancle/Network/Socket.hpp"
#include "Zancle/Network/TcpListener.hpp"
#include "Zancle/Network/TcpSocket.hpp"

#include "Zancle/IO/IO.hpp"

#include "Zancle/Fmt/FmtToString.hpp"

#include "Zancle/Concurrency/Thread.hpp"

#include "Zancle/String/String.hpp"
#include "Zancle/String/StringView.hpp"

#include "Zancle/Chrono/Time.hpp"

#include "Zancle/Base/InitializerList.hpp" // IWYU pragma: keep
#include "Zancle/Base/SizeT.hpp"

#include "Zancle/Trait/IsCopyAssignable.hpp"
#include "Zancle/Trait/IsCopyConstructible.hpp"
#include "Zancle/Trait/IsNothrowMoveAssignable.hpp"
#include "Zancle/Trait/IsNothrowMoveConstructible.hpp"


TEST_CASE("[Network] za::Ftp")
{
    SECTION("Type traits")
    {
        STATIC_CHECK(!ZA_IS_COPY_CONSTRUCTIBLE(za::Ftp));
        STATIC_CHECK(!ZA_IS_COPY_ASSIGNABLE(za::Ftp));
        STATIC_CHECK(!ZA_IS_NOTHROW_MOVE_CONSTRUCTIBLE(za::Ftp));
        STATIC_CHECK(!ZA_IS_NOTHROW_MOVE_ASSIGNABLE(za::Ftp));
    }

    SECTION("Response")
    {
        SECTION("Type traits")
        {
            STATIC_CHECK(ZA_IS_COPY_CONSTRUCTIBLE(za::Ftp::Response));
            STATIC_CHECK(ZA_IS_COPY_ASSIGNABLE(za::Ftp::Response));
            STATIC_CHECK(ZA_IS_NOTHROW_MOVE_CONSTRUCTIBLE(za::Ftp::Response));
            STATIC_CHECK(ZA_IS_NOTHROW_MOVE_ASSIGNABLE(za::Ftp::Response));
        }

        SECTION("Construction")
        {
            SECTION("Default constructor")
            {
                const za::Ftp::Response response;
                CHECK(!response.isOk());
                CHECK(response.getStatus() == za::Ftp::Response::Status::InvalidResponse);
                CHECK(response.getMessage().empty());
            }

            SECTION("Status constructor")
            {
                const za::Ftp::Response response(za::Ftp::Response::Status::InvalidFile);
                CHECK(!response.isOk());
                CHECK(response.getStatus() == za::Ftp::Response::Status::InvalidFile);
                CHECK(response.getMessage().empty());
            }

            SECTION("Status and message constructor")
            {
                const za::Ftp::Response response(za::Ftp::Response::Status::Ok, "Ok");
                CHECK(response.isOk());
                CHECK(response.getStatus() == za::Ftp::Response::Status::Ok);
                CHECK(response.getMessage() == "Ok");
            }
        }

        SECTION("isOk()")
        {
            CHECK(za::Ftp::Response(za::Ftp::Response::Status::RestartMarkerReply).isOk());
            CHECK(za::Ftp::Response(za::Ftp::Response::Status::Ok).isOk());
            CHECK(za::Ftp::Response(za::Ftp::Response::Status::NeedPassword).isOk());
            CHECK(!za::Ftp::Response(za::Ftp::Response::Status::ServiceUnavailable).isOk());
            CHECK(!za::Ftp::Response(za::Ftp::Response::Status::CommandUnknown).isOk());
            CHECK(!za::Ftp::Response(za::Ftp::Response::Status::InvalidResponse).isOk());
        }
    }

    SECTION("DirectoryResponse")
    {
        SECTION("Construction")
        {
            const za::Ftp::DirectoryResponse directoryResponse(za::Ftp::Response(za::Ftp::Response::Status::Ok, "Ok"));
            CHECK(directoryResponse.isOk());
            CHECK(directoryResponse.getStatus() == za::Ftp::Response::Status::Ok);
            CHECK(directoryResponse.getMessage() == "Ok");
            CHECK(directoryResponse.getDirectory() == "Ok");
        }

        SECTION("getDirectory()")
        {
            CHECK(za::Ftp::DirectoryResponse(za::Ftp::Response{}).getDirectory().empty());
            CHECK(za::Ftp::DirectoryResponse(za::Ftp::Response{za::Ftp::Response::Status::Ok, "/usr/local/lib"}).getDirectory() ==
                  "/usr/local/lib");

            const auto directoryOf = [](const za::StringView message)
            {
                return za::Ftp::DirectoryResponse(za::Ftp::Response{za::Ftp::Response::Status::DirectoryOk, message})
                    .getDirectory();
            };

            CHECK(directoryOf(" \"/home\"") == "/home");
            CHECK(directoryOf(" \"/home\" is the \"current\" directory") == "/home");
            CHECK(directoryOf(" \"/my \"\"quoted\"\" dir\" is the current directory") == "/my \"quoted\" dir");
            CHECK(directoryOf(" \"/a\"\"\"") == "/a\"");
            CHECK(directoryOf(" \"/unterminated") == "/unterminated");
            CHECK(directoryOf(" \"\"").empty());
            CHECK(directoryOf(" \"").empty());
        }
    }

    SECTION("ListingResponse")
    {
        SECTION("Construction")
        {
            const za::Ftp::ListingResponse listingResponse(za::Ftp::Response(za::Ftp::Response::Status::Ok), "");
            CHECK(listingResponse.isOk());
            CHECK(listingResponse.getStatus() == za::Ftp::Response::Status::Ok);
            CHECK(listingResponse.getMessage().empty());
            CHECK(listingResponse.getListing().empty());
        }

        SECTION("getListing()")
        {
            const za::Ftp::ListingResponse listingResponse(za::Ftp::Response(za::Ftp::Response::Status::Ok),
                                                           "foo\r\nbar\r\nbaz");

            const za::String vec[]{"foo", "bar"};
            CHECK(listingResponse.getListing().valueEquals(vec, 2));
        }
    }
}


#ifdef ZA_RUN_LOOPBACK_TESTS

namespace
{
////////////////////////////////////////////////////////////
/// \brief Receive one line, with its line ending
///
////////////////////////////////////////////////////////////
[[nodiscard]] za::String receiveLine(za::TcpSocket& socket)
{
    za::String line;
    char       c{};
    za::SizeT  received{};

    while (!line.endsWith("\r\n") && socket.receive(&c, 1u, received) == za::Socket::Status::Done)
        line += c;

    return line;
}


////////////////////////////////////////////////////////////
void sendAll(za::TcpSocket& socket, const za::StringView data)
{
    (void)socket.send(data.data(), data.size());
}


////////////////////////////////////////////////////////////
/// \brief Connect to a local server that sends `pieces` one after the other, and then answers one command with 200
///
////////////////////////////////////////////////////////////
[[nodiscard]] za::Ftp::Response getGreeting(const std::initializer_list<za::StringView> pieces)
{
    auto listener = za::TcpListener::create(za::Socket::AnyPort, /* isBlocking */ true, za::IpAddress::LocalHost).value();

    const za::Thread thread{[&]
    {
        auto connection = listener.accept().socket;
        if (!connection.hasValue())
            return;

        for (const za::StringView piece : pieces)
        {
            sendAll(*connection, piece);
            za::ThisThread::sleepFor(za::milliseconds(20));
        }

        if (receiveLine(*connection) == "NOOP\r\n")
            sendAll(*connection, "200 Okay\r\n");
    }};

    za::Ftp                 ftp;
    const za::Ftp::Response greeting = ftp.connect(za::IpAddress::LocalHost, listener.getLocalPort());

    // Nothing of the greeting must be left for the next command
    if (greeting.isOk())
    {
        const za::Ftp::Response response = ftp.keepAlive();
        CHECK(response.getStatus() == za::Ftp::Response::Status::Ok);
        CHECK(response.getMessage() == " Okay");
    }

    return greeting;
}

} // namespace


TEST_CASE("[Network] za::Ftp Loopback")
{
    SECTION("Responses")
    {
        const auto check = [](const std::initializer_list<za::StringView> pieces, const za::StringView message)
        {
            const za::Ftp::Response greeting = getGreeting(pieces);
            CHECK(greeting.getStatus() == za::Ftp::Response::Status::ServiceReady);
            CHECK(greeting.getMessage() == message);
        };

        check({"220 Welcome\r\n"}, " Welcome");
        check({"220 Wel", "come\r\n"}, " Welcome");
        check({"2", "20", " Welcome\r", "\n"}, " Welcome");
        check({"220 \n"}, " ");
        check({"220\r\n"}, "");

        check({"220-Welcome\r\n  to\r\n\r\n221 this\r\n 220 server\r\n220-and\r\n220 Ready\r\n"},
              "-Welcome\nto\n221 this\n220 server\n220-and\n220 Ready");

        check({"120 Ready in 2 minutes\r\n", "120 Ready in 1 minute\r\n", "220 Welcome\r\n"}, " Welcome");
        check({"120 Ready soon\r\n220 Welcome\r\n"}, " Welcome");

        // Longer than the buffer that receives the data
        za::String longText = "220-Welcome\r\n";
        for (int i = 0; i < 100; ++i)
            longText += "220-0123456789012345678901234567890123456789\r\n";
        longText += "220 Ready\r\n";

        const za::Ftp::Response greeting = getGreeting({longText});
        CHECK(greeting.getStatus() == za::Ftp::Response::Status::ServiceReady);
        CHECK(greeting.getMessage().size() == longText.size() - 106u);
        CHECK(greeting.getMessage().endsWith("220 Ready"));
    }

    SECTION("Invalid responses")
    {
        CHECK(getGreeting({"Welcome\r\n"}).getStatus() == za::Ftp::Response::Status::InvalidResponse);
    }

    SECTION("Login")
    {
        for (const za::StringView userReply : {"230 Logged in\r\n", "331 Need password\r\n", "332 Need account\r\n"})
        {
            auto listener = za::TcpListener::create(za::Socket::AnyPort, /* isBlocking */ true, za::IpAddress::LocalHost)
                                .value();

            const za::Thread thread{[&]
            {
                auto connection = listener.accept().socket;
                if (!connection.hasValue())
                    return;

                sendAll(*connection, "220 Welcome\r\n");
                (void)receiveLine(*connection); // USER
                sendAll(*connection, userReply);

                if (receiveLine(*connection) != "PASS secret\r\n")
                    sendAll(*connection, "200 Okay\r\n");
                else if (userReply.startsWith("230"))
                    sendAll(*connection, "503 Bad sequence of commands\r\n");
                else
                    sendAll(*connection, "230 Logged in\r\n");
            }};

            za::Ftp ftp;
            CHECK(ftp.connect(za::IpAddress::LocalHost, listener.getLocalPort()).isOk());
            CHECK(ftp.login("name", "secret").getStatus() == za::Ftp::Response::Status::LoggedIn);
        }
    }

    SECTION("Commands with a line break are not sent")
    {
        auto listener = za::TcpListener::create(za::Socket::AnyPort, /* isBlocking */ true, za::IpAddress::LocalHost).value();

        const za::Thread thread{[&]
        {
            auto connection = listener.accept().socket;
            if (!connection.hasValue())
                return;

            sendAll(*connection, "220 Welcome\r\n");
            sendAll(*connection, receiveLine(*connection) == "PWD\r\n" ? "257 \"/home\"\r\n" : "500 Unknown command\r\n");
        }};

        using Status = za::Ftp::Response::Status;

        za::Ftp ftp;
        CHECK(ftp.connect(za::IpAddress::LocalHost, listener.getLocalPort()).isOk());

        CHECK(ftp.changeDirectory("directory\r\nDELE file").getStatus() == Status::ParametersUnknown);
        CHECK(ftp.changeDirectory("directory\nDELE file").getStatus() == Status::ParametersUnknown);
        CHECK(ftp.changeDirectory("directory\r").getStatus() == Status::ParametersUnknown);
        CHECK(ftp.deleteFile("file\r\nNOOP").getStatus() == Status::ParametersUnknown);
        CHECK(ftp.login("name\r\nNOOP", "password").getStatus() == Status::ParametersUnknown);
        CHECK(ftp.sendCommand("NOOP\r\nNOOP").getStatus() == Status::ParametersUnknown);

        // Functions that send several commands do not send the first ones either
        CHECK(ftp.login("name", "password\r\nNOOP").getStatus() == Status::ParametersUnknown);
        CHECK(ftp.renameFile("file", "file\r\nNOOP").getStatus() == Status::ParametersUnknown);
        CHECK(ftp.getDirectoryListing("directory\r\nNOOP").getStatus() == Status::ParametersUnknown);
        CHECK(ftp.download("file\r\nNOOP", ".").getStatus() == Status::ParametersUnknown);
        CHECK(ftp.upload("file", "directory\r\nNOOP").getStatus() == Status::ParametersUnknown);

        // The connection can still be used
        CHECK(ftp.getWorkingDirectory().getDirectory() == "/home");
    }

    SECTION("Transfers")
    {
        auto listener = za::TcpListener::create(za::Socket::AnyPort, /* isBlocking */ true, za::IpAddress::LocalHost).value();
        auto dataListener = za::TcpListener::create(za::Socket::AnyPort, /* isBlocking */ true, za::IpAddress::LocalHost)
                                .value();

        // Serves one transfer, and then the command PWD
        const za::Thread thread{[&]
        {
            auto connection = listener.accept().socket;
            if (!connection.hasValue())
                return;

            const int port = dataListener.getLocalPort();
            sendAll(*connection, "220 Welcome\r\n");
            (void)receiveLine(*connection); // PASV
            sendAll(*connection, za::fmtToString("227 Passive (127,0,0,1,{},{})\r\n", port / 256, port % 256));

            auto dataConnection = dataListener.accept().socket;
            if (!dataConnection.hasValue())
                return;

            (void)receiveLine(*connection); // TYPE
            sendAll(*connection, "200 Type set\r\n");

            const za::String command    = receiveLine(*connection);
            const bool       isDownload = command.startsWith("RETR");
            sendAll(*connection, "150 Opening\r\n");

            if (isDownload)
                sendAll(*dataConnection, "contents");

            const bool isReceived = isDownload || receiveLine(*dataConnection) == "contents";
            const bool isOk       = isReceived && command.find('\\') == za::String::nPos; // the server only knows `/`
            dataConnection->disconnect();
            sendAll(*connection, isOk ? "226 Transfer complete\r\n" : "451 Error\r\n");

            (void)receiveLine(*connection); // PWD
            sendAll(*connection, "257 \"/home\"\r\n");
        }};

        za::Ftp ftp;
        CHECK(ftp.connect(za::IpAddress::LocalHost, listener.getLocalPort()).isOk());

        SECTION("Download")
        {
            const za::testing::TemporaryFile file;
            CHECK(ftp.download(file.getPath().getFilename(), file.getPath().getParent()).getStatus() ==
                  za::Ftp::Response::Status::ClosingDataConnection);

            za::String contents;
            CHECK(za::readFromFile(file.getPath(), contents));
            CHECK(contents == "contents");
        }

        SECTION("Download from a directory")
        {
            const za::testing::TemporaryFile file;
            CHECK(ftp.download("directory" / file.getPath().getFilename(), file.getPath().getParent()).getStatus() ==
                  za::Ftp::Response::Status::ClosingDataConnection);
        }

        SECTION("Download to a directory that does not exist")
        {
            const za::testing::TemporaryFile missing;
            CHECK(ftp.download("remote.txt", missing.getPath()).getStatus() == za::Ftp::Response::Status::InvalidFile);
        }

        SECTION("Upload")
        {
            const za::testing::TemporaryFile file("contents");
            CHECK(ftp.upload(file.getPath(), "").getStatus() == za::Ftp::Response::Status::ClosingDataConnection);
        }

        SECTION("Upload to a directory")
        {
            const za::testing::TemporaryFile file("contents");
            CHECK(ftp.upload(file.getPath(), "directory").getStatus() == za::Ftp::Response::Status::ClosingDataConnection);
        }

        // The transfer leaves no response behind
        const za::Ftp::DirectoryResponse directory = ftp.getWorkingDirectory();
        CHECK(directory.getStatus() == za::Ftp::Response::Status::DirectoryOk);
        CHECK(directory.getDirectory() == "/home");
    }

    SECTION("Passive mode without a valid address")
    {
        for (const za::StringView reply :
             {"200 fine\r\n", "227 (127,0,0,1,4)\r\n", "227 (127,0,0,1,256,1)\r\n", "227 (127,0,0,,4,1)\r\n"})
        {
            auto listener = za::TcpListener::create(za::Socket::AnyPort, /* isBlocking */ true, za::IpAddress::LocalHost)
                                .value();

            const za::Thread thread{[&]
            {
                auto connection = listener.accept().socket;
                if (!connection.hasValue())
                    return;

                sendAll(*connection, "220 Welcome\r\n");
                if (receiveLine(*connection) == "PASV\r\n")
                    sendAll(*connection, reply);
            }};

            za::Ftp ftp;
            CHECK(ftp.connect(za::IpAddress::LocalHost, listener.getLocalPort()).isOk());
            CHECK(ftp.getDirectoryListing().getStatus() == za::Ftp::Response::Status::InvalidResponse);
        }
    }
}

#endif
