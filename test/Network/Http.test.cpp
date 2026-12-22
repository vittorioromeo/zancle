#include "StringifyIpAddressUtil.hpp"
#include "StringifyZbStringUtil.hpp"
#include "Tst/Tst.hpp"

#include "Zancle/Network/Http.hpp"

#include "Zancle/Network/IpAddress.hpp"
#include "Zancle/Network/Socket.hpp"
#include "Zancle/Network/TcpListener.hpp"
#include "Zancle/Network/TcpSocket.hpp"

#include "Zancle/Fmt/FmtToString.hpp"

#include "Zancle/Concurrency/Thread.hpp"

#include "Zancle/String/String.hpp"
#include "Zancle/String/StringView.hpp"

#include "Zancle/Chrono/Time.hpp"

#include "Zancle/Base/Macros.hpp"
#include "Zancle/Base/SizeT.hpp"

#include "Zancle/Trait/IsCopyAssignable.hpp"
#include "Zancle/Trait/IsCopyConstructible.hpp"
#include "Zancle/Trait/IsMoveConstructible.hpp"
#include "Zancle/Trait/IsNothrowMoveAssignable.hpp"
#include "Zancle/Trait/IsNothrowMoveConstructible.hpp"


TEST_CASE("[Network] za::Http")
{
    SECTION("Type traits")
    {
        STATIC_CHECK(!ZA_IS_COPY_CONSTRUCTIBLE(za::Http));
        STATIC_CHECK(!ZA_IS_COPY_ASSIGNABLE(za::Http));
        STATIC_CHECK(!ZA_IS_NOTHROW_MOVE_CONSTRUCTIBLE(za::Http));
        STATIC_CHECK(!ZA_IS_NOTHROW_MOVE_ASSIGNABLE(za::Http));
    }

    SECTION("setHost")
    {
        za::Http http;

        SECTION("Valid host w/ prefix")
        {
            CHECK(http.setHost("http://google.com"));
        }

        SECTION("Valid host w/o prefix")
        {
            CHECK(http.setHost("google.com"));
        }

        SECTION("Invalid host w/ prefix")
        {
            CHECK(!http.setHost("http://dummy"));
        }

        SECTION("Invalid host w/o prefix")
        {
            CHECK(!http.setHost("dummy"));
        }
    }

    SECTION("Request")
    {
        SECTION("Type traits")
        {
            STATIC_CHECK(ZA_IS_COPY_CONSTRUCTIBLE(za::Http::Request));
            STATIC_CHECK(ZA_IS_COPY_ASSIGNABLE(za::Http::Request));
            STATIC_CHECK(ZA_IS_MOVE_CONSTRUCTIBLE(za::Http::Request));
            STATIC_CHECK(ZA_IS_NOTHROW_MOVE_ASSIGNABLE(za::Http::Request));
        }

        SECTION("Requests with a line break in the header are not sent")
        {
            using Status = za::Http::Response::Status;

            za::Http          http; // Without a host, a valid request fails to connect
            za::Http::Request request;

            const auto statusOf = [&] { return http.sendRequest(request).getStatus(); };

            SECTION("None")
            {
                request.setField("X-Name", "name");
                request.setBody("two\r\nlines");
                CHECK(statusOf() == Status::ConnectionFailed);
            }

            SECTION("Value")
            {
                for (const char* const value : {"name\r\nX-Admin: 1", "name\nX-Admin: 1", "name\r", "\n"})
                {
                    request.setField("X-Name", value);
                    CHECK(statusOf() == Status::BadRequest);
                }
            }

            SECTION("Name")
            {
                request.setField("X-Admin: 1\r\nX-Name", "name");
                CHECK(statusOf() == Status::BadRequest);
            }

            SECTION("URI")
            {
                request.setUri("/ HTTP/1.0\r\nX-Admin: 1\r\n");
                CHECK(statusOf() == Status::BadRequest);
            }
        }
    }

    SECTION("Response")
    {
        SECTION("Type traits")
        {
            STATIC_CHECK(ZA_IS_COPY_CONSTRUCTIBLE(za::Http::Response));
            STATIC_CHECK(ZA_IS_COPY_ASSIGNABLE(za::Http::Response));
            STATIC_CHECK(ZA_IS_MOVE_CONSTRUCTIBLE(za::Http::Response));
            STATIC_CHECK(ZA_IS_NOTHROW_MOVE_ASSIGNABLE(za::Http::Response));
        }

        SECTION("Construction")
        {
            const za::Http::Response response;
            CHECK(response.getField("").empty());
            CHECK(response.getStatus() == za::Http::Response::Status::ConnectionFailed);
            CHECK(response.getMajorHttpVersion() == 0);
            CHECK(response.getMinorHttpVersion() == 0);
            CHECK(response.getBody().empty());
        }
    }
}


#ifdef ZA_RUN_LOOPBACK_TESTS

namespace
{
////////////////////////////////////////////////////////////
/// \brief Local server that answers one request with a canned reply
///
////////////////////////////////////////////////////////////
struct LocalServer
{
    za::TcpListener
        listener = za::TcpListener::create(za::Socket::AnyPort, /* isBlocking */ true, za::IpAddress::LocalHost).value();
    unsigned short port = listener.getLocalPort();
    za::String     request; //!< First bytes received from the client

    [[nodiscard]] za::Http::Response exchange(za::Http& http, const za::StringView reply)
    {
        const za::Thread thread{[&]
        {
            auto connection = listener.accept().socket;
            if (!connection.hasValue())
                return;

            char      buffer[1024];
            za::SizeT received = 0;
            if (connection->receive(buffer, sizeof(buffer), received) != za::Socket::Status::Done)
                return;

            request.assign(buffer, received);
            (void)connection->send(reply.data(), reply.size());
        }};

        return http.sendRequest(za::Http::Request{}, za::milliseconds(2000));
    }
};

} // namespace


TEST_CASE("[Network] za::Http Loopback")
{
    LocalServer server;
    za::Http    http("127.0.0.1", server.port);

    SECTION("Copy and move")
    {
        za::Http::Request request("/path");
        za::Http::Request requestCopy(request);
        za::Http::Request requestMove(ZA_MOVE(requestCopy));
        request = requestMove;
        request = ZA_MOVE(requestMove);

        const za::Http::Response response = server.exchange(http, "HTTP/1.1 200 OK\r\nServer: test\r\n\r\nhello");
        CHECK(response.getStatus() == za::Http::Response::Status::Ok);
        CHECK(response.getBody() == "hello");

        za::Http::Response copy(response);
        CHECK(copy.getField("Server") == "test");
        CHECK(copy.getBody() == "hello");

        const za::Http::Response move(ZA_MOVE(copy));
        CHECK(move.getField("Server") == "test");
        CHECK(move.getBody() == "hello");

        za::Http::Response assigned;
        assigned = response;
        CHECK(assigned.getBody() == "hello");

        assigned = za::Http::Response{};
        CHECK(assigned.getStatus() == za::Http::Response::Status::ConnectionFailed);
        CHECK(assigned.getBody().empty());
    }

    SECTION("setHost() leaves HTTPS when the new host does not use it")
    {
        for (const char* const host : {"http://127.0.0.1", "127.0.0.1"})
        {
            CHECK(http.setHost("https://127.0.0.1", server.port));
            CHECK(http.setHost(host, server.port));

            const za::Http::Response response = server.exchange(http, "HTTP/1.1 200 OK\r\n\r\nhello");
            CHECK(server.request.toStringView().startsWith("GET / HTTP/1.0\r\n"));
            CHECK(response.getBody() == "hello");
        }
    }

    SECTION("Whitespace around the value of a field is optional")
    {
        const za::Http::Response response = server.exchange(http,
                                                            "HTTP/1.1 200 OK\r\n"
                                                            "A:1\r\n"
                                                            "B:  two words \t\r\n"
                                                            "C:\r\n"
                                                            "Transfer-Encoding:chunked\r\n"
                                                            "\r\n"
                                                            "5\r\nhello\r\n"
                                                            "0\r\n"
                                                            "Trailer:x\r\n"
                                                            "\r\n");

        CHECK(response.getField("A") == "1");
        CHECK(response.getField("B") == "two words");
        CHECK(response.getField("C").empty());
        CHECK(response.getField("Trailer") == "x");
        CHECK(response.getBody() == "hello");
    }

    SECTION("Bytes outside of ASCII in the status line")
    {
        const za::Http::Response response = server.exchange(http, "\xC8TTP/\xE9.\xE9 200 OK\r\n\r\n");
        CHECK(response.getStatus() == za::Http::Response::Status::InvalidResponse);
    }

    SECTION("Chunked body")
    {
        constexpr za::StringView header = "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n";

        const auto bodyOf = [&](const za::StringView chunks)
        {
            za::String reply(header);
            reply.append(chunks);
            return server.exchange(http, reply).getBody();
        };

        CHECK(bodyOf("5;extension\r\nhello\r\nA\r\n, \r\nworld!\r\n0\r\n\r\n") == "hello, \r\nworld!");
        CHECK(bodyOf("0\r\n\r\n").empty());
        CHECK(bodyOf("400\r\nless than a chunk") == "less than a chunk");
        CHECK(bodyOf("FFFFFFFF\r\n").empty());
    }

    SECTION("Several transfer encodings")
    {
        const auto bodyOf = [&](const za::StringView encodings)
        {
            return server
                .exchange(http,
                          za::fmtToString("HTTP/1.1 200 OK\r\nTransfer-Encoding: {}\r\n\r\n5\r\nhello\r\n0\r\n\r\n", encodings))
                .getBody();
        };

        CHECK(bodyOf("gzip, chunked") == "hello");
        CHECK(bodyOf("gzip,Chunked") == "hello");
        CHECK(bodyOf("deflate, gzip, \tchunked") == "hello");
        CHECK(bodyOf("gzip") == "5\r\nhello\r\n0\r\n\r\n");
        CHECK(bodyOf("notchunked") == "5\r\nhello\r\n0\r\n\r\n");
    }

    SECTION("Interim responses")
    {
        const za::Http::Response response = server.exchange(http,
                                                            "HTTP/1.1 100 Continue\r\n\r\n"
                                                            "HTTP/1.1 103 Early Hints\r\nLink: </style.css>\r\n\r\n"
                                                            "HTTP/1.1 103 Early Hints\r\nLink: </script.js>\r\n\r\n"
                                                            "HTTP/1.1 200 OK\r\nServer: test\r\n\r\nhello");

        CHECK(response.getStatus() == za::Http::Response::Status::Ok);
        CHECK(response.getField("Server") == "test");
        CHECK(response.getField("Link").empty());
        CHECK(response.getBody() == "hello");

        // Without a final response
        const za::Http::Response unfinished = server.exchange(http,
                                                              "HTTP/1.1 103 Early Hints\r\nLink: </style.css>\r\n\r\n");
        CHECK(unfinished.getStatus() == za::Http::Response::Status::InvalidResponse);
        CHECK(unfinished.getField("Link").empty());

        // What follows this one is not HTTP
        const za::Http::Response switching = server.exchange(http,
                                                             "HTTP/1.1 101 Switching Protocols\r\nUpgrade: "
                                                             "test\r\n\r\nhello");
        CHECK(static_cast<int>(switching.getStatus()) == 101);
        CHECK(switching.getField("Upgrade") == "test");
        CHECK(switching.getBody() == "hello");
    }

    SECTION("Status codes")
    {
        CHECK(server.exchange(http, "HTTP/1.1 416 Range Not Satisfiable\r\n\r\n").getStatus() ==
              za::Http::Response::Status::RangeNotSatisfiable);
    }

    SECTION("The Host field contains the port if it is not the default one")
    {
        (void)server.exchange(http, "HTTP/1.1 200 OK\r\n\r\n");
        CHECK(server.request.contains(za::fmtToString("host: 127.0.0.1:{}\r\n", server.port)));
    }
}

#endif


#ifdef ZA_RUN_CONNECTION_TESTS

TEST_CASE("[Network] za::Http Connection")
{
    SECTION("HTTP Connection")
    {
        za::Http http("http://github.com");

        SECTION("Request Index")
        {
            const za::Http::Response         response = http.sendRequest(za::Http::Request{}, za::milliseconds(250));
            const za::Http::Response::Status status   = response.getStatus();

            CHECK(response.getMajorHttpVersion() != 0);
            CHECK(status == za::Http::Response::Status::MovedPermanently);
            CHECK(response.getField("Location") == "https://github.com/");
            CHECK(response.getField("location") == "https://github.com/");
        }

        SECTION("Request Resource")
        {
            const za::Http::Response         response = http.sendRequest(za::Http::Request("vittorioromeo/zancle"),
                                                                         za::milliseconds(250));
            const za::Http::Response::Status status   = response.getStatus();

            CHECK(response.getMajorHttpVersion() != 0);
            CHECK(status == za::Http::Response::Status::MovedPermanently);
            CHECK(response.getField("Location") == "https://github.com/vittorioromeo/zancle");
            CHECK(response.getField("location") == "https://github.com/vittorioromeo/zancle");
        }
    }

    SECTION("HTTPS Connection")
    {
        za::Http http("https://github.com");

        SECTION("Request Index")
        {
            const za::Http::Response         response = http.sendRequest(za::Http::Request{}, za::milliseconds(250));
            const za::Http::Response::Status status   = response.getStatus();

            CHECK(response.getMajorHttpVersion() != 0);
            CHECK(status == za::Http::Response::Status::Ok);
            CHECK(!response.getField("Server").empty());
            CHECK(!response.getField("server").empty());
            CHECK(!response.getField("Content-Type").empty());
            CHECK(!response.getField("content-type").empty());
            CHECK(!response.getBody().empty());
        }

        SECTION("Request Resource")
        {
            const za::Http::Response         response = http.sendRequest(za::Http::Request("vittorioromeo/zancle"),
                                                                         za::milliseconds(250));
            const za::Http::Response::Status status   = response.getStatus();

            CHECK(response.getMajorHttpVersion() != 0);
            CHECK(status == za::Http::Response::Status::Ok);
            CHECK(!response.getField("Server").empty());
            CHECK(!response.getField("server").empty());
            CHECK(!response.getField("Content-Type").empty());
            CHECK(!response.getField("content-type").empty());
            CHECK(response.getBody().find("zancle") != za::StringView::nPos);
        }

        SECTION("Request Non-Existant Resource")
        {
            const za::Http::Response response       = http.sendRequest(za::Http::Request("vittorioromeo/"
                                                                                         "REPOSITORYTHATDOESNOTEXIST"),
                                                                       za::milliseconds(250));
            const za::Http::Response::Status status = response.getStatus();

            CHECK(response.getMajorHttpVersion() != 0);
            CHECK(status == za::Http::Response::Status::NotFound);
            CHECK(!response.getField("Server").empty());
            CHECK(!response.getField("server").empty());
        }

        SECTION("HEAD Request")
        {
            http.setHost("https://codeload.github.com");

            za::Http::Request request("vittorioromeo/zancle/zip/refs/heads/master", za::Http::Request::Method::Head);
            request.setHttpVersion(1, 1);

            const za::Http::Response         response = http.sendRequest(request, za::milliseconds(250));
            const za::Http::Response::Status status   = response.getStatus();

            CHECK(response.getMajorHttpVersion() == 1);
            CHECK(response.getMinorHttpVersion() == 1);
            CHECK(status == za::Http::Response::Status::Ok);
            CHECK(response.getField("Content-Type") == "application/zip");
            CHECK(response.getField("content-type") == "application/zip");
            CHECK(response.getField("Content-Disposition").find("zancle-master.zip") != za::StringView::nPos);
            CHECK(response.getField("content-disposition").find("zancle-master.zip") != za::StringView::nPos);
        }
    }
}

#endif
