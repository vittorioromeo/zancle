#include "StringifyIpAddressUtil.hpp"
#include "StringifyOptionalUtil.hpp"
#include "StringifyZbStringUtil.hpp"
#include "Tst/Tst.hpp"

#include "Zancle/Network/IpAddress.hpp"
#include "Zancle/Network/Packet.hpp"
#include "Zancle/Network/Socket.hpp"
#include "Zancle/Network/SocketSelector.hpp"
#include "Zancle/Network/TcpListener.hpp"
#include "Zancle/Network/TcpSocket.hpp"

#include "Zancle/String/String.hpp"
#include "Zancle/String/StringView.hpp"
#include "Zancle/String/Utf8String.hpp"

#include "Zancle/Chrono/Clock.hpp"
#include "Zancle/Chrono/Time.hpp"

#include "Zancle/Container/Vector.hpp"

#include "Zancle/Vocabulary/Optional.hpp"

#include "Zancle/Base/Macros.hpp"
#include "Zancle/Base/SizeT.hpp"


namespace
{
////////////////////////////////////////////////////////////
constexpr za::StringView commonName = "Zancle TLS Example"; // Part of certificate


////////////////////////////////////////////////////////////
// Generated with: openssl ecparam -out key.pem -name secp384r1 -genkey
constexpr za::StringView privateKey = R"(-----BEGIN EC PARAMETERS-----
BgUrgQQAIg==
-----END EC PARAMETERS-----
-----BEGIN EC PRIVATE KEY-----
MIGkAgEBBDBk0sxXYgP7M/WWZt2k3AQOVSkQ2GKi6EMRsUSQlq1EUF7P2IT2Fc41
FBNPwOIHiOmgBwYFK4EEACKhZANiAATEdENJ5ESMznhouovGEkkJewpuP+tl0TY7
sygE7cUa9t8/ZYiJcu0wcokzwTKPbh1daMGq9W9rRmDhcNaI5uX4kSa8PHN36MRA
G6dkijFhCxjblBRE0kewNxgie6tUecg=
-----END EC PRIVATE KEY-----)";


////////////////////////////////////////////////////////////
// Generated with: openssl ec -in key.pem -aes128 -passout pass:secret
constexpr za::StringView encryptedPrivateKey = R"(-----BEGIN EC PRIVATE KEY-----
Proc-Type: 4,ENCRYPTED
DEK-Info: AES-128-CBC,BEB5BA8CBEC29F200FCF832B81FCDFD9

ddA+V9BFxBU8BE+BUZNOEjH0lLnZJJ3qDK9xKmGaUsijsbvzaWCvzoBY5sCVnKvb
JYuOlX5KBFyZ9SXAPzRr6O1+LwEuz4obwsmO5rMnlqj13Nzo63NuIUTAjcLnlMfY
9dhQb7sOZ37cpjDZ6KV05Onpg5NhQJ0E8v7YvX4B5kul1N6VqSn/Xpat2Alk4Tj6
Y7H8GStl/Er/jvJ4Ax5fLvel0X8bQF7tqMTrUM/QynM=
-----END EC PRIVATE KEY-----)";


////////////////////////////////////////////////////////////
// Generated with:
//   openssl req -new -key key.pem -x509 -nodes -days 36500 -sha384 -out cert.pem -subj '/CN=Zancle TLS Example'
constexpr za::StringView certificate = R"(-----BEGIN CERTIFICATE-----
MIIBzTCCAVSgAwIBAgIUB+ctqlbZ2JNceThZn8qGl/s7riowCgYIKoZIzj0EAwMw
HTEbMBkGA1UEAwwSWmFuY2xlIFRMUyBFeGFtcGxlMCAXDTI2MDYwNjE2MjkwOVoY
DzIxMjYwNTEzMTYyOTA5WjAdMRswGQYDVQQDDBJaYW5jbGUgVExTIEV4YW1wbGUw
djAQBgcqhkjOPQIBBgUrgQQAIgNiAATEdENJ5ESMznhouovGEkkJewpuP+tl0TY7
sygE7cUa9t8/ZYiJcu0wcokzwTKPbh1daMGq9W9rRmDhcNaI5uX4kSa8PHN36MRA
G6dkijFhCxjblBRE0kewNxgie6tUecijUzBRMB0GA1UdDgQWBBSsz0pqwlk7Yt8a
+Q1XD2tgjh6zUTAfBgNVHSMEGDAWgBSsz0pqwlk7Yt8a+Q1XD2tgjh6zUTAPBgNV
HRMBAf8EBTADAQH/MAoGCCqGSM49BAMDA2cAMGQCMBwvi2koqbLo604lrPEaxeDN
40i0E09FrLwHkj9Ve1yFol7Pdsf15WtrA+Gh1XE9uAIwAQKpxAv8C6u1A0zAJinX
J+GKVnopO18y+yqKdqFZadjJxKdwKGUUJarjgBJNrn/j
-----END CERTIFICATE-----)";


////////////////////////////////////////////////////////////
[[nodiscard]] bool rangesAreEqual(auto itBegin, auto itEnd, auto it2Begin)
{
    for (auto it = itBegin; it != itEnd; ++it, ++it2Begin)
        if (*it != *it2Begin)
            return false;

    return true;
}

} // namespace


#ifdef ZA_RUN_LOOPBACK_TESTS

namespace
{
////////////////////////////////////////////////////////////
/// \brief Two ends of a connection, both non-blocking
///
////////////////////////////////////////////////////////////
struct ConnectedPair
{
    za::TcpSocket client;
    za::TcpSocket server;
};


////////////////////////////////////////////////////////////
[[nodiscard]] ConnectedPair makeConnectedPair()
{
    auto listener = za::TcpListener::create(za::Socket::AnyPort, /* isBlocking */ true, za::IpAddress::LocalHost).value();
    auto client = za::TcpSocket::create(/* isBlocking */ true).value();

    REQUIRE(client.connect(za::IpAddress::LocalHost, listener.getLocalPort()) == za::Socket::Status::Done);

    auto server = listener.accept().socket;
    REQUIRE(server.hasValue());

    client.setBlocking(false);
    server->setBlocking(false);

    return {ZA_MOVE(client), ZA_MOVE(*server)};
}


////////////////////////////////////////////////////////////
/// \brief Call `f` until it returns `true`, for a bounded time
///
////////////////////////////////////////////////////////////
[[nodiscard]] bool pollUntil(auto&& f)
{
    const auto start = za::Clock::now();

    while (za::Clock::now() - start < za::seconds(5.f))
        if (f())
            return true;

    return false;
}


////////////////////////////////////////////////////////////
/// \brief Move all the bytes that are available in `from` to `to`
///
////////////////////////////////////////////////////////////
void relay(za::TcpSocket& from, za::TcpSocket& to)
{
    char      data[4096];
    za::SizeT received{};

    if (from.receive(data, sizeof(data), received) == za::Socket::Status::Done)
        CHECK(to.send(data, received, received) == za::Socket::Status::Done);
}


////////////////////////////////////////////////////////////
[[nodiscard]] bool isTlsComplete(za::TcpSocket& client, za::TcpSocket& server)
{
    const bool serverComplete = server.setupTlsServer(certificate, privateKey) == za::TcpSocket::TlsStatus::HandshakeComplete;

    return client.setupTlsClient(commonName.to<za::String>(), certificate) == za::TcpSocket::TlsStatus::HandshakeComplete &&
           serverComplete;
}

} // namespace


TEST_CASE("[Network] za::Tcp Loopback")
{
    using Byte = unsigned char;

    constexpr za::SizeT nTestDataBytes = 1024 * 1024;
    za::Vector<Byte>    testData(nTestDataBytes);

    for (za::SizeT i = 0u; i < nTestDataBytes; ++i)
        testData[i] = static_cast<Byte>(i % 256u);

    const auto* sendEnd = testData.data() + testData.size();

    za::Vector<Byte> buffer(testData.size());
    const auto*      recvEnd = buffer.data() + buffer.size();

    auto tcpListenerOpt = za::TcpListener::create(za::Socket::AnyPort, /* isBlocking */ false);
    REQUIRE(tcpListenerOpt.hasValue());

    auto& tcpListener = *tcpListenerOpt;

    const auto localPort = tcpListener.getLocalPort();
    CHECK_FALSE(localPort == 0);

    SECTION("Non-TLS")
    {
        auto clientSocketOpt = za::TcpSocket::create(/* isBlocking */ false);
        REQUIRE(clientSocketOpt.hasValue());

        auto& clientSocket = *clientSocketOpt;

        CHECK(clientSocket.connect(za::IpAddress(127, 0, 0, 1), localPort, za::milliseconds(750)) ==
              za::TcpSocket::Status::NotReady);

        auto start = za::Clock::now();

        za::Optional<za::TcpSocket> serverSocketOpt;
        while (true)
        {
            auto result = tcpListener.accept();

            REQUIRE(((result.status == za::TcpListener::Status::NotReady) ||
                     (result.status == za::TcpListener::Status::Done)));

            if (result.status == za::TcpListener::Status::Done)
            {
                serverSocketOpt = ZA_MOVE(result.socket);
                break;
            }

            REQUIRE((za::Clock::now() - start < za::milliseconds(750)));
        }

        REQUIRE(serverSocketOpt.hasValue());
        auto& serverSocket = *serverSocketOpt;

        // The accepted connection already inherits the listener's non-blocking state.
        CHECK(clientSocket.getRemoteAddress().hasValue());
        CHECK(serverSocket.getRemoteAddress().hasValue());
        CHECK_FALSE(clientSocket.getLocalPort() == 0);
        CHECK_FALSE(serverSocket.getLocalPort() == 0);
        CHECK_FALSE(clientSocket.getRemotePort() == 0);
        CHECK_FALSE(serverSocket.getRemotePort() == 0);

        CHECK(!serverSocket.getCurrentCiphersuiteName().hasValue());
        CHECK(!clientSocket.getCurrentCiphersuiteName().hasValue());

        const auto* sendPtr = testData.data();
        auto*       recvPtr = buffer.data();

        start = za::Clock::now();

        while (true)
        {
            if (sendPtr != sendEnd)
            {
                za::SizeT  sent{};
                const auto status = serverSocket.send(sendPtr, static_cast<za::SizeT>(sendEnd - sendPtr), sent);
                REQUIRE_FALSE(status == za::TcpSocket::Status::Error);
                REQUIRE_FALSE(status == za::TcpSocket::Status::Disconnected);
                sendPtr += sent;
            }
            else if (serverSocket.getRemoteAddress())
            {
                serverSocket.disconnect();
            }

            {
                za::SizeT  received{};
                const auto status = clientSocket.receive(recvPtr, static_cast<za::SizeT>(recvEnd - recvPtr), received);
                REQUIRE_FALSE(status == za::TcpSocket::Status::Error);
                if (received > 0)
                    REQUIRE_FALSE(status == za::TcpSocket::Status::Disconnected);
                recvPtr += received;

                if (status == za::TcpSocket::Status::Disconnected)
                {
                    clientSocket.disconnect();
                    break;
                }
            }

            REQUIRE((za::Clock::now() - start < za::milliseconds(750)));
        }

        CHECK(rangesAreEqual(buffer.begin(), buffer.end(), testData.begin()));
    }

    SECTION("TLS")
    {
        auto clientSocketOpt = za::TcpSocket::create(/* isBlocking */ false);
        REQUIRE(clientSocketOpt.hasValue());
        auto& clientSocket = *clientSocketOpt;

        REQUIRE(clientSocket.connect(za::IpAddress(127, 0, 0, 1), localPort, za::milliseconds(750)) ==
                za::TcpSocket::Status::NotReady);

        auto start = za::Clock::now();

        za::Optional<za::TcpSocket> serverSocketOpt;
        while (true)
        {
            auto result = tcpListener.accept();

            REQUIRE(((result.status == za::TcpListener::Status::NotReady) ||
                     (result.status == za::TcpListener::Status::Done)));

            if (result.status == za::TcpListener::Status::Done)
            {
                serverSocketOpt = ZA_MOVE(result.socket);
                break;
            }

            REQUIRE((za::Clock::now() - start < za::milliseconds(750)));
        }

        REQUIRE(serverSocketOpt.hasValue());
        auto& serverSocket = *serverSocketOpt;

        // The accepted connection already inherits the listener's non-blocking state.
        CHECK(clientSocket.getRemoteAddress().hasValue());
        CHECK(serverSocket.getRemoteAddress().hasValue());
        CHECK_FALSE(clientSocket.getLocalPort() == 0);
        CHECK_FALSE(serverSocket.getLocalPort() == 0);
        CHECK_FALSE(clientSocket.getRemotePort() == 0);
        CHECK_FALSE(serverSocket.getRemotePort() == 0);

        const auto* sendPtr = testData.data();
        auto*       recvPtr = buffer.data();

        start = za::Clock::now();

        while (true)
        {
            const auto serverStatus = serverSocket.setupTlsServer(certificate, privateKey);

            REQUIRE_FALSE(serverStatus == za::TcpSocket::TlsStatus::Error);
            REQUIRE_FALSE(serverStatus == za::TcpSocket::TlsStatus::NotConnected);

            const auto clientStatus = clientSocket.setupTlsClient(commonName.to<za::String>(), certificate);

            REQUIRE_FALSE(clientStatus == za::TcpSocket::TlsStatus::Error);
            REQUIRE_FALSE(clientStatus == za::TcpSocket::TlsStatus::NotConnected);

            if ((serverStatus == za::TcpSocket::TlsStatus::HandshakeComplete) &&
                (clientStatus == za::TcpSocket::TlsStatus::HandshakeComplete))
                break;

            REQUIRE((za::Clock::now() - start < za::milliseconds(750)));
        }

        CHECK(serverSocket.getCurrentCiphersuiteName().hasValue());
        CHECK(clientSocket.getCurrentCiphersuiteName().hasValue());
        CHECK(serverSocket.getCurrentCiphersuiteName() == clientSocket.getCurrentCiphersuiteName());

        start = za::Clock::now();

        while (true)
        {
            if (sendPtr != sendEnd)
            {
                za::SizeT  sent{};
                const auto status = serverSocket.send(sendPtr, static_cast<za::SizeT>(sendEnd - sendPtr), sent);
                REQUIRE_FALSE(status == za::TcpSocket::Status::Error);
                REQUIRE_FALSE(status == za::TcpSocket::Status::Disconnected);
                sendPtr += sent;
            }
            else if (serverSocket.getRemoteAddress())
            {
                serverSocket.disconnect();
            }

            {
                za::SizeT  received{};
                const auto status = clientSocket.receive(recvPtr, static_cast<za::SizeT>(recvEnd - recvPtr), received);
                REQUIRE_FALSE(status == za::TcpSocket::Status::Error);
                if (received > 0)
                    REQUIRE_FALSE(status == za::TcpSocket::Status::Disconnected);
                recvPtr += received;

                if (status == za::TcpSocket::Status::Disconnected)
                {
                    clientSocket.disconnect();
                    break;
                }
            }

            REQUIRE((za::Clock::now() - start < za::milliseconds(750)));
        }

        CHECK(rangesAreEqual(buffer.begin(), buffer.end(), testData.begin()));
    }
}


TEST_CASE("[Network] za::Tcp Loopback partially sent packet")
{
    auto [client, server] = makeConnectedPair();

    const za::Vector<unsigned char> data(1024u * 1024u, static_cast<unsigned char>(7));

    za::Packet packet;
    packet.append(data.data(), data.size());

    // Nobody receives, so a part of a packet does not fit in the end (some systems can also refuse the whole packet)
    CHECK(pollUntil([&] { return client.send(packet) != za::Socket::Status::Done; }));

    auto [otherClient, otherServer] = makeConnectedPair();
    za::Packet received;

    SECTION("Packet with new contents")
    {
        packet.clear();
        packet << 1234;
        CHECK(otherClient.send(packet) == za::Socket::Status::Done);
        CHECK(pollUntil([&] { return otherServer.receive(received) == za::Socket::Status::Done; }));

        int value{};
        received >> value;
        CHECK(value == 1234);
        CHECK(received.endOfPacket());
    }

    SECTION("Same packet after a lost connection")
    {
        server.disconnect();
        CHECK(pollUntil([&] { return client.send(packet) == za::Socket::Status::Disconnected; }));

        bool isSent = false;
        CHECK(pollUntil([&]
        {
            isSent = isSent || otherClient.send(packet) == za::Socket::Status::Done;
            return otherServer.receive(received) == za::Socket::Status::Done;
        }));

        CHECK(isSent);
        CHECK(received.getDataSize() == data.size());
    }
}


TEST_CASE("[Network] za::Tcp Loopback TLS and moved sockets")
{
    auto [client, server] = makeConnectedPair();

    // Move the client during the handshake, too
    CHECK(client.setupTlsClient(commonName.to<za::String>(), certificate) == za::TcpSocket::TlsStatus::HandshakeStarted);

    za::TcpSocket movedClient(ZA_MOVE(client));
    REQUIRE(pollUntil([&] { return isTlsComplete(movedClient, server); }));

    auto [otherClient, otherServer] = makeConnectedPair();
    otherClient                     = ZA_MOVE(movedClient);

    constexpr za::StringView message = "hello";

    char      buffer[64];
    za::SizeT count{};

    CHECK(otherClient.send(message.data(), message.size(), count) == za::Socket::Status::Done);
    CHECK(pollUntil([&] { return server.receive(buffer, sizeof(buffer), count) == za::Socket::Status::Done; }));
    CHECK(za::StringView(buffer, count) == message);

    CHECK(server.send(message.data(), message.size(), count) == za::Socket::Status::Done);
    CHECK(pollUntil([&] { return otherClient.receive(buffer, sizeof(buffer), count) == za::Socket::Status::Done; }));
    CHECK(za::StringView(buffer, count) == message);
}


TEST_CASE("[Network] za::Tcp Loopback TLS without verification")
{
    auto [client, server] = makeConnectedPair();

    CHECK(pollUntil([&]
    {
        const bool serverComplete = server.setupTlsServer(certificate, privateKey) ==
                                    za::TcpSocket::TlsStatus::HandshakeComplete;

        return client.setupTlsClient("another name", /* verifyPeer */ false) == za::TcpSocket::TlsStatus::HandshakeComplete &&
               serverComplete;
    }));
}


TEST_CASE("[Network] za::Tcp Loopback TLS with an encrypted private key")
{
    auto [client, server] = makeConnectedPair();

    SECTION("Correct password")
    {
        CHECK(pollUntil([&]
        {
            const bool serverComplete = server.setupTlsServer(certificate, encryptedPrivateKey, "secret") ==
                                        za::TcpSocket::TlsStatus::HandshakeComplete;

            return client.setupTlsClient(commonName.to<za::String>(), certificate) ==
                       za::TcpSocket::TlsStatus::HandshakeComplete &&
                   serverComplete;
        }));
    }

    SECTION("Wrong password")
    {
        CHECK(server.setupTlsServer(certificate, encryptedPrivateKey, "wrong") == za::TcpSocket::TlsStatus::Error);
    }

    SECTION("No password")
    {
        CHECK(server.setupTlsServer(certificate, encryptedPrivateKey) == za::TcpSocket::TlsStatus::Error);
    }
}


TEST_CASE("[Network] za::Tcp Loopback TLS and closed connection")
{
    auto [client, server] = makeConnectedPair();
    REQUIRE(pollUntil([&] { return isTlsComplete(client, server); }));

    constexpr za::StringView message = "hello";

    char      buffer[64];
    za::SizeT count{};

    // Closing a socket that has unread data resets the connection
    CHECK(client.send(message.data(), message.size(), count) == za::Socket::Status::Done);
    {
        const za::TcpSocket closed(ZA_MOVE(server));
    }

    za::Socket::Status status{};
    CHECK(pollUntil([&]
    {
        status = client.receive(buffer, sizeof(buffer), count);
        return status != za::Socket::Status::Partial && status != za::Socket::Status::NotReady;
    }));

    CHECK(status == za::Socket::Status::Disconnected);
}


TEST_CASE("[Network] za::Tcp Loopback TLS and interrupted send")
{
    auto [client, server] = makeConnectedPair();
    REQUIRE(pollUntil([&] { return isTlsComplete(client, server); }));

    // The bytes depend on their position in the stream, so that lost and repeated ones are noticed
    const auto byteAt = [](const za::SizeT i) { return static_cast<unsigned char>((i * 2'654'435'761u) >> 24u); };

    unsigned char buffer[20'000];
    za::SizeT     nSent     = 0;
    za::SizeT     nReceived = 0;
    bool          isIntact  = true;

    const auto sendNext = [&](const za::SizeT size)
    {
        for (za::SizeT i = 0; i < size; ++i)
            buffer[i] = byteAt(nSent + i);

        za::SizeT  count{};
        const auto status = client.send(buffer, size, count);
        nSent += count;
        return status;
    };

    const auto receiveNext = [&]
    {
        za::SizeT  count{};
        const auto status = server.receive(buffer, sizeof(buffer), count);

        for (za::SizeT i = 0; i < count; ++i)
            isIntact = isIntact && buffer[i] == byteAt(nReceived + i);

        nReceived += count;
        return status;
    };

    // Nobody receives, so that a call is interrupted when it already encrypted its data
    za::Socket::Status status{};
    CHECK(pollUntil([&] { return (status = sendNext(10'000)) != za::Socket::Status::Done; }));
    CHECK(status == za::Socket::Status::Partial);

    za::SizeT nextSize = 0;

    SECTION("Continue with the same amount of data")
    {
        nextSize = 10'000;
    }

    SECTION("Continue with more data")
    {
        nextSize = 20'000;
    }

    SECTION("Continue with less data")
    {
        nextSize = 1000;
    }

    SECTION("Skip the unsent data and continue with other data")
    {
        // The peer still gets the skipped data, but nothing of what follows may be lost
        nSent += 10'000;
        nextSize = 1000;
    }

    SECTION("Continue in blocking mode")
    {
        CHECK(pollUntil([&] { return receiveNext() != za::Socket::Status::Done; }));
        client.setBlocking(true);
        CHECK(sendNext(1000) == za::Socket::Status::Done);
        CHECK(sendNext(20'000) == za::Socket::Status::Done);
        client.setBlocking(false);
        nextSize = 10'000;
    }

    SECTION("Continue with another connection")
    {
        client.disconnect();

        auto [newClient, newServer] = makeConnectedPair();
        client                      = ZA_MOVE(newClient);
        server                      = ZA_MOVE(newServer);
        REQUIRE(pollUntil([&] { return isTlsComplete(client, server); }));

        nSent     = 0;
        nReceived = 0;
        nextSize  = 1000;
    }

    int nCallsLeft = 20;
    CHECK(pollUntil([&]
    {
        (void)receiveNext();
        nCallsLeft -= sendNext(nextSize) == za::Socket::Status::Done ? 1 : 0;
        return nCallsLeft == 0;
    }));

    CHECK(pollUntil([&]
    {
        (void)receiveNext();
        return nReceived >= nSent;
    }));

    CHECK(nReceived == nSent);
    CHECK(isIntact);
}


TEST_CASE("[Network] za::Tcp Loopback TLS errors")
{
    constexpr za::StringView secret = "secret";

    char      buffer[4096];
    za::SizeT count{};

    // The client talks to the server through a relay, which can tamper with the connection
    auto [client, relayClientSide] = makeConnectedPair();
    auto [relayServerSide, server] = makeConnectedPair();

    // Whether nothing readable reaches the relay after an attempt of the client to send data
    const auto isSecretKept = [&]
    {
        CHECK(client.send(secret.data(), secret.size(), count) == za::Socket::Status::Error);
        CHECK(count == 0u);
        client.disconnect();

        za::String         seen;
        za::Socket::Status status{};

        CHECK(pollUntil([&]
        {
            status = relayClientSide.receive(buffer, sizeof(buffer), count);
            seen.append(buffer, count);
            return status == za::Socket::Status::Disconnected;
        }));

        return !seen.contains(secret);
    };

    SECTION("Failed handshake")
    {
        constexpr za::StringView junk = "This is not a TLS record";
        CHECK(relayClientSide.send(junk.data(), junk.size(), count) == za::Socket::Status::Done);

        CHECK(pollUntil([&]
        { return client.setupTlsClient(commonName.to<za::String>(), certificate) == za::TcpSocket::TlsStatus::Error; }));

        CHECK(client.setupTlsClient(commonName.to<za::String>(), certificate) == za::TcpSocket::TlsStatus::Error);
        CHECK(client.receive(buffer, sizeof(buffer), count) == za::Socket::Status::Error);
        CHECK(isSecretKept());
    }

    SECTION("Certificate that cannot be loaded")
    {
        CHECK(client.setupTlsClient(commonName.to<za::String>(), "This is not a certificate") ==
              za::TcpSocket::TlsStatus::Error);
        CHECK(client.receive(buffer, sizeof(buffer), count) == za::Socket::Status::Error);
        CHECK(client.setupTlsClient(commonName.to<za::String>(), certificate) == za::TcpSocket::TlsStatus::Error);
        CHECK(isSecretKept());

        // The error belongs to the connection, not to the object
        auto [newClient, newServer] = makeConnectedPair();
        client                      = ZA_MOVE(newClient);

        CHECK(client.send(secret.data(), secret.size(), count) == za::Socket::Status::Done);
        CHECK(pollUntil([&] { return newServer.receive(buffer, sizeof(buffer), count) == za::Socket::Status::Done; }));
        CHECK(za::StringView(buffer, count) == secret);

        CHECK(pollUntil([&] { return isTlsComplete(client, newServer); }));
        CHECK(client.send(secret.data(), secret.size(), count) == za::Socket::Status::Done);
        CHECK(pollUntil([&] { return newServer.receive(buffer, sizeof(buffer), count) == za::Socket::Status::Done; }));
        CHECK(za::StringView(buffer, count) == secret);
    }

    SECTION("Private key that cannot be loaded")
    {
        CHECK(server.setupTlsServer(certificate, "This is not a private key") == za::TcpSocket::TlsStatus::Error);
        CHECK(server.send(secret.data(), secret.size(), count) == za::Socket::Status::Error);
        CHECK(server.receive(buffer, sizeof(buffer), count) == za::Socket::Status::Error);
    }

    SECTION("Tampered record")
    {
        REQUIRE(pollUntil([&]
        {
            relay(relayClientSide, relayServerSide);
            relay(relayServerSide, relayClientSide);
            return isTlsComplete(client, server);
        }));

        constexpr char tamperedRecord
            [] = "\x17\x03\x03\x00\x20"
                 "0123456789abcdef0123456789abcdef";
        CHECK(relayClientSide.send(tamperedRecord, sizeof(tamperedRecord) - 1u, count) == za::Socket::Status::Done);

        za::Socket::Status status{};
        CHECK(pollUntil([&]
        {
            status = client.receive(buffer, sizeof(buffer), count);
            return status != za::Socket::Status::Partial && status != za::Socket::Status::NotReady;
        }));

        CHECK(status == za::Socket::Status::Error);
        CHECK(client.receive(buffer, sizeof(buffer), count) == za::Socket::Status::Error);
        CHECK(!client.getCurrentCiphersuiteName().hasValue());
        CHECK(isSecretKept());
    }
}

#endif
