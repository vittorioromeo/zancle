// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Network/SocketImpl.hpp"

#include "Zancle/Concurrency/Thread.hpp"

#include "Zancle/Chrono/Time.hpp"

#include "Zancle/Vocabulary/Optional.hpp"

#include "Zancle/Base/IntTypes.hpp"
#include "Zancle/Base/Memcpy.hpp"
#include "Zancle/Base/WindowsHeader.hpp"

// clang-format off
#include <winsock2.h>
#include <mswsock.h> // does not include `winsock2.h`, which it needs
#include <ws2tcpip.h>
// clang-format on


namespace
{
////////////////////////////////////////////////////////////
// Windows needs some initialization to get sockets working.
// Every function that needs it and can be the first one that
// is used calls this: static objects can already use sockets
// before the ones of this file are initialized. For the same
// reason there is no cleanup, they can also use them until
// the end.
////////////////////////////////////////////////////////////
void ensureWinsockStarted()
{
    WSADATA init;

    [[maybe_unused]] static const int result = WSAStartup(MAKEWORD(2, 2), &init);
}


////////////////////////////////////////////////////////////
// Unlike `getpeername`, this is false during a non-blocking connection attempt
[[nodiscard]] bool isConnected(SOCKET handle)
{
    DWORD seconds = 0;
    int   length  = sizeof(seconds);
    getsockopt(handle, SOL_SOCKET, SO_CONNECT_TIME, reinterpret_cast<char*>(&seconds), &length);

    return seconds != 0xFF'FF'FF'FF;
}
} // namespace


namespace za::priv
{
////////////////////////////////////////////////////////////
SockAddrIn::SockAddrIn() : m_impl(sockaddr_in{})
{
}


////////////////////////////////////////////////////////////
SockAddrIn::~SockAddrIn() = default;


////////////////////////////////////////////////////////////
SockAddrIn::SockAddrIn(const SockAddrIn&) = default;


////////////////////////////////////////////////////////////
SockAddrIn::SockAddrIn(const sockaddr_in& in) : m_impl(in)
{
}


////////////////////////////////////////////////////////////
NetworkShort SockAddrIn::sinPort() const
{
    return m_impl->sin_port;
}


////////////////////////////////////////////////////////////
NetworkLong SockAddrIn::sAddr() const
{
    return m_impl->sin_addr.s_addr;
}


////////////////////////////////////////////////////////////
AddrLength SockAddrIn::size() const
{
    return sizeof(sockaddr_in);
}


////////////////////////////////////////////////////////////
struct FDSet::Impl
{
    fd_set set{};
};


////////////////////////////////////////////////////////////
FDSet::FDSet() = default;


////////////////////////////////////////////////////////////
FDSet::~FDSet() = default;


////////////////////////////////////////////////////////////
FDSet::FDSet(const FDSet&) = default;


////////////////////////////////////////////////////////////
FDSet& FDSet::operator=(const FDSet&) = default;


////////////////////////////////////////////////////////////
void* FDSet::asPtr()
{
    return &m_impl->set;
}


////////////////////////////////////////////////////////////
const void* FDSet::asPtr() const
{
    return &m_impl->set;
}


////////////////////////////////////////////////////////////
SockAddrIn SocketImpl::createAddress(za::U32 address, unsigned short port)
{
    auto addr            = sockaddr_in();
    addr.sin_addr.s_addr = ::htonl(address);
    addr.sin_family      = AF_INET;
    addr.sin_port        = ::htons(port);

    return addr;
}


////////////////////////////////////////////////////////////
za::U32 SocketImpl::inaddrAny()
{
    return INADDR_ANY;
}


////////////////////////////////////////////////////////////
SocketHandle SocketImpl::accept(SocketHandle handle, SockAddrIn& address, AddrLength& length)
{
    return ::accept(handle, reinterpret_cast<sockaddr*>(&*address.m_impl), &length);
}


////////////////////////////////////////////////////////////
bool SocketImpl::listen(SocketHandle handle)
{
    return ::listen(handle, SOMAXCONN) != -1;
}


////////////////////////////////////////////////////////////
bool SocketImpl::getSockName(SocketHandle handle, SockAddrIn& address, AddrLength& length)
{
    return ::getsockname(handle, reinterpret_cast<sockaddr*>(&*address.m_impl), &length) != -1;
}


////////////////////////////////////////////////////////////
bool SocketImpl::getPeerName(SocketHandle handle, SockAddrIn& address, AddrLength& length)
{
    return ::getpeername(handle, reinterpret_cast<sockaddr*>(&*address.m_impl), &length) != -1;
}


////////////////////////////////////////////////////////////
bool SocketImpl::bind(SocketHandle handle, SockAddrIn& address)
{
    return ::bind(handle, reinterpret_cast<sockaddr*>(&*address.m_impl), address.size()) != -1;
}


////////////////////////////////////////////////////////////
bool SocketImpl::connect(SocketHandle handle, SockAddrIn& address)
{
    return ::connect(handle, reinterpret_cast<sockaddr*>(&*address.m_impl), address.size()) != -1;
}


////////////////////////////////////////////////////////////
SocketHandle SocketImpl::invalidSocket()
{
    return INVALID_SOCKET;
}


////////////////////////////////////////////////////////////
NetworkLong SocketImpl::networkToHost(NetworkLong netlong)
{
    return static_cast<NetworkLong>(::ntohl(netlong));
}


////////////////////////////////////////////////////////////
NetworkShort SocketImpl::networkToHost(NetworkShort netshort)
{
    return static_cast<NetworkShort>(::ntohs(netshort));
}


////////////////////////////////////////////////////////////
NetworkLong SocketImpl::hostToNetwork(NetworkLong hostlong)
{
    return static_cast<NetworkLong>(::htonl(hostlong));
}


////////////////////////////////////////////////////////////
NetworkShort SocketImpl::hostToNetwork(NetworkShort hostshort)
{
    return static_cast<NetworkShort>(::htons(hostshort));
}


////////////////////////////////////////////////////////////
bool SocketImpl::waitForConnection(SocketHandle handle, long long timeoutUs)
{
    // A successful attempt makes the socket writable, a failed one is only reported in the exception set
    fd_set writeSet;
    FD_ZERO(&writeSet);
    FD_SET(handle, &writeSet);

    fd_set exceptSet = writeSet;

    // Setup the timeout
    timeval time{};
    time.tv_sec  = static_cast<long>(timeoutUs / 1'000'000);
    time.tv_usec = static_cast<int>(timeoutUs % 1'000'000);

    if (::select(0, nullptr, &writeSet, &exceptSet, &time) <= 0)
        return false;

    if (!FD_ISSET(handle, &exceptSet))
        return true;

    int error  = 0;
    int length = sizeof(error);
    if (getsockopt(handle, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&error), &length) != -1)
        WSASetLastError(error);

    return false;
}


////////////////////////////////////////////////////////////
za::Optional<za::U32> SocketImpl::parseIpv4(const char* data)
{
    in_addr address{};
    if (::inet_pton(AF_INET, data, &address) != 1)
        return za::nullOpt;

    return za::makeOptional<za::U32>(address.s_addr);
}


////////////////////////////////////////////////////////////
SocketImpl::Ipv4StringBuffer SocketImpl::addrToString(za::U32 netLong)
{
    in_addr address{};
    address.s_addr = netLong;

    Ipv4StringBuffer out{};
    ::inet_ntop(AF_INET, &address, out.data, sizeof(out.data));
    return out;
}


////////////////////////////////////////////////////////////
SocketHandle SocketImpl::tcpSocket()
{
    ensureWinsockStarted();
    return ::socket(PF_INET, SOCK_STREAM, 0);
}


////////////////////////////////////////////////////////////
SocketHandle SocketImpl::udpSocket()
{
    ensureWinsockStarted();
    return ::socket(PF_INET, SOCK_DGRAM, 0);
}


////////////////////////////////////////////////////////////
bool SocketImpl::disableNagle(SocketHandle handle)
{
    int yes = 1;
    return setsockopt(handle, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<char*>(&yes), sizeof(yes)) != -1;
}


////////////////////////////////////////////////////////////
bool SocketImpl::enableBroadcast(SocketHandle handle)
{
    int yes = 1;
    return static_cast<bool>(setsockopt(handle, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<char*>(&yes), sizeof(yes)) != -1);
}


////////////////////////////////////////////////////////////
NetworkSSizeT SocketImpl::send(SocketHandle handle, const char* buf, SocketImpl::Size len, int flags)
{
    return ::send(handle, buf, len, flags);
}


////////////////////////////////////////////////////////////
NetworkSSizeT SocketImpl::sendTo(SocketHandle handle, const char* buf, SocketImpl::Size len, int flags, SockAddrIn& address)
{
    return ::sendto(handle, buf, len, flags, reinterpret_cast<sockaddr*>(&*address.m_impl), address.size());
}


////////////////////////////////////////////////////////////
NetworkSSizeT SocketImpl::recv(SocketHandle handle, char* buf, SocketImpl::Size len, int flags)
{
    return ::recv(handle, buf, len, flags);
}


////////////////////////////////////////////////////////////
NetworkSSizeT SocketImpl::recvFrom(SocketHandle handle, char* buf, SocketImpl::Size len, int flags, SockAddrIn& address, AddrLength& length)
{
    return ::recvfrom(handle, buf, len, flags, reinterpret_cast<sockaddr*>(&*address.m_impl), &length);
}


////////////////////////////////////////////////////////////
za::Optional<NetworkLong> SocketImpl::convertToHostname(const char* address)
{
    ensureWinsockStarted();

    addrinfo hints{}; // Zero-initialize
    hints.ai_family = AF_INET;

    addrinfo* result = nullptr;
    if (getaddrinfo(address, nullptr, &hints, &result) == 0 && result != nullptr)
    {
        sockaddr_in sin{};
        ZA_MEMCPY(&sin, result->ai_addr, sizeof(*result->ai_addr));

        const za::U32 ip = sin.sin_addr.s_addr;
        freeaddrinfo(result);

        return za::makeOptional<NetworkLong>(ip);
    }

    return za::nullOpt;
}


////////////////////////////////////////////////////////////
bool SocketImpl::fdIsSet(SocketHandle handle, const FDSet& fdSet)
{
    return FD_ISSET(handle, static_cast<const fd_set*>(fdSet.asPtr()));
}


////////////////////////////////////////////////////////////
void SocketImpl::fdClear(SocketHandle handle, FDSet& fdSet)
{
    FD_CLR(handle, static_cast<fd_set*>(fdSet.asPtr()));
}


////////////////////////////////////////////////////////////
void SocketImpl::fdZero(FDSet& fdSet)
{
    FD_ZERO(static_cast<fd_set*>(fdSet.asPtr()));
}


////////////////////////////////////////////////////////////
int SocketImpl::getFDSetSize()
{
    return FD_SETSIZE;
}


////////////////////////////////////////////////////////////
void SocketImpl::fdSet(SocketHandle handle, FDSet& fdSet)
{
    FD_SET(handle, static_cast<fd_set*>(fdSet.asPtr()));
}


////////////////////////////////////////////////////////////
int SocketImpl::select(int nfds, FDSet* readfds, FDSet* writefds, FDSet* exceptfds, long long timeoutUs)
{
    auto& readSet   = *static_cast<fd_set*>(readfds->asPtr());
    auto& writeSet  = *static_cast<fd_set*>(writefds->asPtr());
    auto& exceptSet = *static_cast<fd_set*>(exceptfds->asPtr());

    // Without any socket, Winsock fails at once instead of waiting
    if (timeoutUs > 0 && readSet.fd_count == 0 && writeSet.fd_count == 0)
    {
        ThisThread::sleepFor(microseconds(timeoutUs));
        return 0;
    }

    // Winsock reports a failed connection attempt only in the exception set, the other systems report it as writable.
    // Leave the connected sockets out: this set also reports urgent data, which nobody reads.
    for (u_int i = 0; i < writeSet.fd_count; ++i)
        if (!isConnected(writeSet.fd_array[i]))
            FD_SET(writeSet.fd_array[i], &exceptSet);

    // Setup the timeout
    timeval time{};
    time.tv_sec  = static_cast<long>(timeoutUs / 1'000'000);
    time.tv_usec = static_cast<int>(timeoutUs % 1'000'000);

    const int result = ::select(nfds, &readSet, &writeSet, &exceptSet, timeoutUs == 0ll ? nullptr : &time);

    if (result > 0)
        for (u_int i = 0; i < exceptSet.fd_count; ++i)
            FD_SET(exceptSet.fd_array[i], &writeSet);

    return result;
}


////////////////////////////////////////////////////////////
void SocketImpl::close(SocketHandle sock)
{
    ZA_ASSERT(sock != invalidSocket());
    closesocket(sock);
}


////////////////////////////////////////////////////////////
void SocketImpl::setBlocking(SocketHandle sock, bool block)
{
    u_long blocking = block ? 0 : 1;
    ioctlsocket(sock, static_cast<long>(FIONBIO), &blocking);
}


////////////////////////////////////////////////////////////
Socket::Status SocketImpl::getErrorStatus()
{
    // clang-format off
    switch (WSAGetLastError())
    {
        case WSAEWOULDBLOCK:  return Socket::Status::NotReady;
        case WSAEALREADY:     return Socket::Status::NotReady;
        case WSAECONNABORTED: return Socket::Status::Disconnected;
        case WSAECONNRESET:   return Socket::Status::Disconnected;
        case WSAETIMEDOUT:    return Socket::Status::Disconnected;
        case WSAENETRESET:    return Socket::Status::Disconnected;
        case WSAENOTCONN:     return Socket::Status::Disconnected;
        case WSAEISCONN:      return Socket::Status::Done; // when connecting a non-blocking socket
        default:              return Socket::Status::Error;
    }
    // clang-format on
}
} // namespace za::priv
