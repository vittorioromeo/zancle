#include "StringifyIpAddressUtil.hpp"
#include "Tst/Tst.hpp"

#include "Zancle/Network/UdpSocket.hpp"

#include "Zancle/Network/IpAddress.hpp"
#include "Zancle/Network/Packet.hpp"
#include "Zancle/Network/Socket.hpp"

#include "Zancle/Concurrency/Thread.hpp"

#include "Zancle/Chrono/Time.hpp"

#include "Zancle/Vocabulary/Optional.hpp"

#include "Zancle/Base/Macros.hpp"
#include "Zancle/Base/SizeT.hpp"

#include "Zancle/Trait/HasVirtualDestructor.hpp"
#include "Zancle/Trait/IsCopyAssignable.hpp"
#include "Zancle/Trait/IsCopyConstructible.hpp"
#include "Zancle/Trait/IsNothrowMoveAssignable.hpp"
#include "Zancle/Trait/IsNothrowMoveConstructible.hpp"


namespace
{
// The order in which static objects of the library and of a program are initialized is not specified
const bool isCreatedByStaticObject = za::UdpSocket::create(/* isBlocking */ true).hasValue();
} // namespace


TEST_CASE("[Network] za::UdpSocket")
{
    SECTION("Type traits")
    {
        STATIC_CHECK(!ZA_IS_COPY_CONSTRUCTIBLE(za::UdpSocket));
        STATIC_CHECK(!ZA_IS_COPY_ASSIGNABLE(za::UdpSocket));
        STATIC_CHECK(ZA_IS_NOTHROW_MOVE_CONSTRUCTIBLE(za::UdpSocket));
        STATIC_CHECK(ZA_IS_NOTHROW_MOVE_ASSIGNABLE(za::UdpSocket));
        STATIC_CHECK(!ZA_HAS_VIRTUAL_DESTRUCTOR(za::UdpSocket));
    }

    SECTION("Constants")
    {
        STATIC_CHECK(za::UdpSocket::MaxDatagramSize == 65'507);
    }

    SECTION("Factory construction")
    {
        auto udpSocketOpt = za::UdpSocket::create(/* isBlocking */ true);
        REQUIRE(udpSocketOpt.hasValue());

        CHECK(udpSocketOpt->getLocalPort() == 0);
        CHECK(isCreatedByStaticObject);
    }

    SECTION("bind()")
    {
        auto udpSocketOpt = za::UdpSocket::create(/* isBlocking */ true);
        REQUIRE(udpSocketOpt.hasValue());

        // Binding to the broadcast address is invalid.
        CHECK(udpSocketOpt->bind(za::Socket::AnyPort, za::IpAddress::Broadcast) == za::Socket::Status::Error);
        CHECK(udpSocketOpt->getLocalPort() == 0);

        // Binding to `AnyPort` picks an available port.
        CHECK(udpSocketOpt->bind(za::Socket::AnyPort) == za::Socket::Status::Done);
        CHECK(udpSocketOpt->getLocalPort() != 0);
    }

    SECTION("send() after bind() (regression: factory refactor)")
    {
        // Regression test: prior to the factory refactor, calling `send` on a
        // UdpSocket that had already been bound failed with `Status::Error`,
        // because `send` unconditionally re-entered the lazy `create()` path
        // which rejected already-initialized sockets. The factory-based
        // design eliminates the lazy-create step entirely.

        auto senderOpt   = za::UdpSocket::create(/* isBlocking */ true);
        auto receiverOpt = za::UdpSocket::create(/* isBlocking */ true);
        REQUIRE(senderOpt.hasValue());
        REQUIRE(receiverOpt.hasValue());

        // Bind both to ephemeral ports on the loopback address. Both must
        // succeed; `send` must still work afterwards on the bound sender.
        REQUIRE(senderOpt->bind(za::Socket::AnyPort, za::IpAddress::LocalHost) == za::Socket::Status::Done);
        REQUIRE(receiverOpt->bind(za::Socket::AnyPort, za::IpAddress::LocalHost) == za::Socket::Status::Done);

        const unsigned short receiverPort = receiverOpt->getLocalPort();
        REQUIRE(receiverPort != 0);

        // Make the receiver non-blocking so that any `receive` failure surfaces
        // quickly if the datagram never arrived.
        receiverOpt->setBlocking(false);

        const char payload[] = "ping";
        CHECK(senderOpt->send(payload, sizeof(payload), za::IpAddress::LocalHost, receiverPort) == za::Socket::Status::Done);

        // Poll a few times to ride out loopback scheduling jitter.
        char                        buffer[sizeof(payload)]{};
        za::SizeT                   received{};
        za::Optional<za::IpAddress> sender;
        unsigned short              senderPort{};

        za::Socket::Status receiveStatus = za::Socket::Status::NotReady;
        for (int attempt = 0; attempt < 100 && receiveStatus != za::Socket::Status::Done; ++attempt)
            receiveStatus = receiverOpt->receive(buffer, sizeof(buffer), received, sender, senderPort);

        REQUIRE(receiveStatus == za::Socket::Status::Done);
        CHECK(received == sizeof(payload));

        for (za::SizeT i = 0; i < sizeof(payload); ++i)
            CHECK(buffer[i] == payload[i]);

        REQUIRE(sender.hasValue());
        CHECK(*sender == za::IpAddress::LocalHost);
        CHECK(senderPort == senderOpt->getLocalPort());
    }

    SECTION("receive() with a buffer that is too small")
    {
        auto senderOpt   = za::UdpSocket::create(/* isBlocking */ true);
        auto receiverOpt = za::UdpSocket::create(/* isBlocking */ false);
        REQUIRE(senderOpt.hasValue());
        REQUIRE(receiverOpt.hasValue());
        REQUIRE(receiverOpt->bind(za::Socket::AnyPort, za::IpAddress::LocalHost) == za::Socket::Status::Done);

        const unsigned short receiverPort = receiverOpt->getLocalPort();

        char                        buffer[32]{};
        za::SizeT                   received{};
        za::Optional<za::IpAddress> sender;
        unsigned short              senderPort{};

        const auto receive = [&]
        {
            za::Socket::Status status = za::Socket::Status::NotReady;
            for (int attempt = 0; attempt < 100 && status == za::Socket::Status::NotReady; ++attempt)
            {
                status = receiverOpt->receive(buffer, sizeof(buffer), received, sender, senderPort);

                if (status == za::Socket::Status::NotReady)
                    za::ThisThread::sleepFor(za::milliseconds(1));
            }

            return status;
        };

        const char payload[100]{};

        // The whole datagram is lost
        REQUIRE(senderOpt->send(payload, 100, za::IpAddress::LocalHost, receiverPort) == za::Socket::Status::Done);
        CHECK(receive() == za::Socket::Status::Error);
        CHECK(received == 0);
        CHECK(!sender.hasValue());

        // An exact fit is not an error, and nothing is left of the previous datagram
        REQUIRE(senderOpt->send(payload, 32, za::IpAddress::LocalHost, receiverPort) == za::Socket::Status::Done);
        CHECK(receive() == za::Socket::Status::Done);
        CHECK(received == 32);
        CHECK(sender.hasValue());
    }

    SECTION("Packets")
    {
        auto senderOpt   = za::UdpSocket::create(/* isBlocking */ true);
        auto receiverOpt = za::UdpSocket::create(/* isBlocking */ false);
        REQUIRE(senderOpt.hasValue());
        REQUIRE(receiverOpt.hasValue());
        REQUIRE(receiverOpt->bind(za::Socket::AnyPort, za::IpAddress::LocalHost) == za::Socket::Status::Done);

        // The second packet is received after a move, with the buffer of the first one
        for (int i = 0; i < 2; ++i)
        {
            za::Packet sent;
            sent << i << 1.5f;
            REQUIRE(senderOpt->send(sent, za::IpAddress::LocalHost, receiverOpt->getLocalPort()) ==
                    za::Socket::Status::Done);

            za::Packet                  received;
            za::Optional<za::IpAddress> sender;
            unsigned short              senderPort{};

            za::Socket::Status status = za::Socket::Status::NotReady;
            for (int attempt = 0; attempt < 100 && status == za::Socket::Status::NotReady; ++attempt)
            {
                status = receiverOpt->receive(received, sender, senderPort);

                if (status == za::Socket::Status::NotReady)
                    za::ThisThread::sleepFor(za::milliseconds(1));
            }

            REQUIRE(status == za::Socket::Status::Done);
            CHECK(received.getDataSize() == sent.getDataSize());

            int   intValue{-1};
            float floatValue{};
            received >> intValue >> floatValue;

            CHECK(intValue == i);
            CHECK(floatValue == 1.5f);

            za::UdpSocket moved = ZA_MOVE(*receiverOpt);
            receiverOpt.emplace(ZA_MOVE(moved));
        }
    }
}
