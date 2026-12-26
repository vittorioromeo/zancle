#include "Zancle/Network/TcpSocket.hpp"

// Other 1st party headers
#include "Tst/Tst.hpp"

#include "Zancle/Network/IpAddress.hpp"
#include "Zancle/Network/IpAddressUtils.hpp"
#include "Zancle/Network/Packet.hpp"
#include "Zancle/Network/Socket.hpp"
#include "Zancle/Network/TcpListener.hpp"

#include "Zancle/String/String.hpp"
#include "Zancle/String/Utf8String.hpp"

#include "Zancle/Container/Vector.hpp"

#include "Zancle/Chrono/Clock.hpp"
#include "Zancle/Chrono/Time.hpp"

#include "Zancle/Vocabulary/Optional.hpp"

#include "Zancle/Trait/HasVirtualDestructor.hpp"
#include "Zancle/Trait/IsCopyAssignable.hpp"
#include "Zancle/Trait/IsCopyConstructible.hpp"
#include "Zancle/Trait/IsNothrowMoveAssignable.hpp"
#include "Zancle/Trait/IsNothrowMoveConstructible.hpp"

#include <chrono>
#include <thread>

#ifdef __linux__
    #include <netinet/in.h>
    #include <sys/socket.h>
    #include <sys/time.h>
    #include <unistd.h>

    #include <csignal>
#endif


TEST_CASE("[Network] za::TcpSocket")
{
    SECTION("Type traits")
    {
        STATIC_CHECK(!ZA_IS_COPY_CONSTRUCTIBLE(za::TcpSocket));
        STATIC_CHECK(!ZA_IS_COPY_ASSIGNABLE(za::TcpSocket));
        STATIC_CHECK(ZA_IS_NOTHROW_MOVE_CONSTRUCTIBLE(za::TcpSocket));
        STATIC_CHECK(ZA_IS_NOTHROW_MOVE_ASSIGNABLE(za::TcpSocket));
        STATIC_CHECK(!ZA_HAS_VIRTUAL_DESTRUCTOR(za::TcpSocket));
    }

    SECTION("Factory construction")
    {
        auto tcpSocketOpt = za::TcpSocket::create(/* isBlocking */ true);
        REQUIRE(tcpSocketOpt.hasValue());

        CHECK(tcpSocketOpt->getLocalPort() == 0);
        CHECK(!tcpSocketOpt->getRemoteAddress().hasValue());
        CHECK(tcpSocketOpt->getRemotePort() == 0);
        CHECK(!tcpSocketOpt->getCurrentCiphersuiteName().hasValue());
    }
}


#if defined(ZA_RUN_LOOPBACK_TESTS) && defined(__linux__)

TEST_CASE("[Network] za::TcpSocket connect() and signals")
{
    // This listener accepts nobody and has no space for waiting clients, so that further attempts get no answer
    const int listener = ::socket(AF_INET, SOCK_STREAM, 0);

    sockaddr_in address{};
    address.sin_family      = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t size          = sizeof(address);

    REQUIRE(::bind(listener, reinterpret_cast<const sockaddr*>(&address), size) == 0);
    REQUIRE(::listen(listener, 0) == 0);
    REQUIRE(::getsockname(listener, reinterpret_cast<sockaddr*>(&address), &size) == 0);

    const unsigned short port = ntohs(address.sin_port);

    auto waiting0 = za::TcpSocket::create(/* isBlocking */ false).value();
    auto waiting1 = za::TcpSocket::create(/* isBlocking */ false).value();
    (void)waiting0.connect(za::IpAddress::LocalHost, port);
    (void)waiting1.connect(za::IpAddress::LocalHost, port);

    // Send a signal every 50 ms
    struct sigaction action{};
    struct sigaction oldAction{};
    action.sa_handler = [](int) {};
    REQUIRE(::sigaction(SIGALRM, &action, &oldAction) == 0);

    itimerval timer{};
    timer.it_interval.tv_usec = 50'000;
    timer.it_value.tv_usec    = 50'000;
    REQUIRE(::setitimer(ITIMER_REAL, &timer, nullptr) == 0);

    auto       socket  = za::TcpSocket::create(/* isBlocking */ true).value();
    const auto start   = za::Clock::now();
    const auto status  = socket.connect(za::IpAddress::LocalHost, port, za::milliseconds(300));
    const auto elapsed = za::Clock::now() - start;

    timer = {};
    ::setitimer(ITIMER_REAL, &timer, nullptr);
    ::sigaction(SIGALRM, &oldAction, nullptr);
    ::close(listener);

    CHECK(status == za::Socket::Status::NotReady);
    CHECK(elapsed.asMilliseconds() >= 299);
    CHECK(elapsed.asMilliseconds() < 1000);
}

#endif


#ifdef ZA_RUN_CONNECTION_TESTS

TEST_CASE("[Network] za::TcpSocket Connection")
{
    SECTION("Connection")
    {
        const auto githubAddress = za::IpAddressUtils::resolve("github.com");
        REQUIRE(githubAddress.hasValue());

        auto tcpSocketOpt = za::TcpSocket::create(/* isBlocking */ true);
        REQUIRE(tcpSocketOpt.hasValue());

        auto& tcpSocket = *tcpSocketOpt;

        CHECK(tcpSocket.setupTlsServer("", "") == za::TcpSocket::TlsStatus::NotConnected);
        CHECK(tcpSocket.setupTlsClient("") == za::TcpSocket::TlsStatus::NotConnected);

        SECTION("Non-TLS")
        {
            CHECK(tcpSocket.connect(*githubAddress, 80, za::milliseconds(1000)) == za::TcpSocket::Status::Done);
            CHECK_FALSE(tcpSocket.getCurrentCiphersuiteName().hasValue());
        }

        SECTION("TLS")
        {
            CHECK(tcpSocket.connect(*githubAddress, 443, za::milliseconds(1000)) == za::TcpSocket::Status::Done);
            CHECK(tcpSocket.setupTlsClient("github.com") == za::TcpSocket::TlsStatus::HandshakeComplete);

            SECTION("Ciphersuite")
            {
                REQUIRE(tcpSocket.getCurrentCiphersuiteName().hasValue());
                CHECK_FALSE(tcpSocket.getCurrentCiphersuiteName()->empty());
            }
        }
    }
}

#endif

TEST_CASE("[Network] Partial packet sends reuse one snapshot per socket")
{
    struct CountingPacket : za::Packet
    {
        int         calls{};
        const void* onSend(za::SizeT& size) override
        {
            ++calls;
            return Packet::onSend(size);
        }
    } payload;

    using Status  = za::Socket::Status;
    auto listener = za::TcpListener::create(za::Socket::AnyPort, true, za::IpAddress::LocalHost).value();
    auto client   = za::TcpSocket::create(true).value();
    REQUIRE(client.connect(za::IpAddress::LocalHost, listener.getLocalPort()) == Status::Done);
    auto server = listener.accept().socket.value();
    client.setBlocking(false);
    server.setBlocking(false);

    za::Vector<char> bytes;
    bytes.resize(8u * 1024u * 1024u);
    bytes.back() = 'x';
    payload.append(bytes.data(), bytes.size());
    auto sent = client.send(payload);
    REQUIRE((sent == Status::Partial || sent == Status::Done));
    CHECK(payload.calls == 1);

    if (sent == Status::Partial)
    {
        za::Packet unrelated;
        CHECK(client.send(unrelated) == Status::Error);

        auto second = za::TcpSocket::create(true).value();
        REQUIRE(second.connect(za::IpAddress::LocalHost, listener.getLocalPort()) == Status::Done);
        auto peer = listener.accept().socket.value();
        second.setBlocking(false);
        const auto independent = second.send(payload);
        CHECK((independent == Status::Partial || independent == Status::Done));
        CHECK(payload.calls == 2);
    }

    const auto serializations = payload.calls;
    za::Packet received;
    auto       status   = Status::NotReady;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (status == Status::NotReady && std::chrono::steady_clock::now() < deadline)
    {
        status = server.receive(received);
        if (sent == Status::Partial)
            sent = client.send(payload);
        std::this_thread::yield();
    }

    CHECK(sent == Status::Done);
    REQUIRE(status == Status::Done);
    CHECK(payload.calls == serializations);
    REQUIRE(received.getDataSize() == bytes.size());
    CHECK(static_cast<const char*>(received.getData())[bytes.size() - 1] == 'x');
}
