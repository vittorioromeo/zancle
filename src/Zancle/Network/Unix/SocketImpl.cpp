// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Network/SocketImpl.hpp"

#include "Zancle/Network/Socket.hpp"
#include "Zancle/Network/SocketHandle.hpp"

#include "Zancle/Err/Err.hpp"

#include "Zancle/Chrono/Clock.hpp"
#include "Zancle/Chrono/Time.hpp"

#include "Zancle/Math/MinMax.hpp"

#include "Zancle/Vocabulary/Optional.hpp"

#include "Zancle/Base/Assert.hpp"
#include "Zancle/Base/IntTypes.hpp"
#include "Zancle/Base/Memcpy.hpp"
#include "Zancle/Base/SizeT.hpp"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#ifdef __CLANGD__
    #include <asm-generic/socket.h>
    #include <bits/types/struct_timeval.h>
#endif

#include <cerrno>

// TODO P1: major repetition with Win32 impl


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
SockAddrIn SocketImpl::createAddress(za::U32 address, unsigned short port)
{
    auto addr            = sockaddr_in();
    addr.sin_addr.s_addr = priv::SocketImpl::hostToNetwork(address);
    addr.sin_family      = AF_INET;
    addr.sin_port        = priv::SocketImpl::hostToNetwork(port);

#if defined(ZA_SYSTEM_MACOS)
    addr.sin_len = sizeof(addr);
#endif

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
NetworkLong SocketImpl::networkToHost(NetworkLong netlong)
{
    return ::ntohl(netlong);
}


////////////////////////////////////////////////////////////
NetworkShort SocketImpl::networkToHost(NetworkShort netshort)
{
    return ::ntohs(netshort);
}


////////////////////////////////////////////////////////////
NetworkLong SocketImpl::hostToNetwork(NetworkLong hostlong)
{
    return ::htonl(hostlong);
}


////////////////////////////////////////////////////////////
NetworkShort SocketImpl::hostToNetwork(NetworkShort hostshort)
{
    return ::htons(hostshort);
}


////////////////////////////////////////////////////////////
SocketHandle SocketImpl::invalidSocket()
{
    return -1;
}


////////////////////////////////////////////////////////////
void SocketImpl::close(SocketHandle sock)
{
    ZA_ASSERT(sock != invalidSocket());
    ::close(sock);
}


////////////////////////////////////////////////////////////
void SocketImpl::setBlocking(SocketHandle sock, bool block)
{
    const int  status    = fcntl(sock, F_GETFL);
    const auto blockFlag = block ? (status & ~O_NONBLOCK) : (status | O_NONBLOCK);

    if (fcntl(sock, F_SETFL, blockFlag) == -1)
        priv::errMsg("Failed to set file status flags: {}", errno);
}


////////////////////////////////////////////////////////////
Socket::Status SocketImpl::getErrorStatus()
{
    // The following are sometimes equal to EWOULDBLOCK,
    // so we have to make a special case for them in order
    // to avoid having double values in the switch case
    if ((errno == EAGAIN) || (errno == EINPROGRESS))
        return Socket::Status::NotReady;

    // clang-format off
    switch (errno)
    {
        case EWOULDBLOCK:  return Socket::Status::NotReady;
        case ECONNABORTED: return Socket::Status::Disconnected;
        case ECONNRESET:   return Socket::Status::Disconnected;
        case ETIMEDOUT:    return Socket::Status::Disconnected;
        case ENETRESET:    return Socket::Status::Disconnected;
        case ENOTCONN:     return Socket::Status::Disconnected;
        case EPIPE:        return Socket::Status::Disconnected;
        default:           return Socket::Status::Error;
    }
    // clang-format on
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
    return ::socket(PF_INET, SOCK_STREAM, 0);
}


////////////////////////////////////////////////////////////
SocketHandle SocketImpl::udpSocket()
{
    return ::socket(PF_INET, SOCK_DGRAM, 0);
}


////////////////////////////////////////////////////////////
bool SocketImpl::disableNagle(SocketHandle handle)
{
    int yes = 1;
    return setsockopt(handle, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<char*>(&yes), sizeof(yes)) != -1;
}


////////////////////////////////////////////////////////////
bool SocketImpl::disableSigpipe([[maybe_unused]] SocketHandle handle)
{
#ifdef SO_NOSIGPIPE
    int yes = 1;
    return setsockopt(handle, SOL_SOCKET, SO_NOSIGPIPE, reinterpret_cast<char*>(&yes), sizeof(yes)) != -1;
#else
    return true;
#endif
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
    return ::send(handle, buf, static_cast<za::SizeT>(len), flags);
}


////////////////////////////////////////////////////////////
NetworkSSizeT SocketImpl::sendTo(SocketHandle handle, const char* buf, SocketImpl::Size len, int flags, SockAddrIn& address)
{
    return ::sendto(handle,
                    buf,
                    static_cast<za::SizeT>(len),
                    flags,
                    reinterpret_cast<sockaddr*>(&*address.m_impl),
                    address.size());
}


////////////////////////////////////////////////////////////
NetworkSSizeT SocketImpl::recv(SocketHandle handle, char* buf, SocketImpl::Size len, int flags)
{
    return ::recv(handle, buf, static_cast<za::SizeT>(len), flags);
}


////////////////////////////////////////////////////////////
NetworkSSizeT SocketImpl::recvFrom(SocketHandle handle, char* buf, SocketImpl::Size len, int flags, SockAddrIn& address, AddrLength& length)
{
    iovec block{buf, static_cast<za::SizeT>(len)};

    msghdr message{};
    message.msg_name    = &*address.m_impl;
    message.msg_namelen = length;
    message.msg_iov     = &block;
    message.msg_iovlen  = 1;

    const NetworkSSizeT result = ::recvmsg(handle, &message, flags);

    // Like Windows, fail if the datagram was cut because the buffer is too small
    if (result >= 0 && (message.msg_flags & MSG_TRUNC) != 0)
    {
        errno = EMSGSIZE;
        return -1;
    }

    length = message.msg_namelen;
    return result;
}


////////////////////////////////////////////////////////////
za::Optional<NetworkLong> SocketImpl::convertToHostname(const char* address)
{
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
bool SocketImpl::waitForConnection(SocketHandle handle, long long timeoutUs)
{
    // Not `select`, which is limited to handles smaller than `FD_SETSIZE`
    pollfd entry{};
    entry.fd     = handle;
    entry.events = POLLOUT;

    const Time start = Clock::now();
    while (true)
    {
        const long long remainingUs = za::max(timeoutUs - (Clock::now() - start).asMicroseconds(), 0ll);

        // Rounded up
        const long long timeoutMs = remainingUs / 1000 + (remainingUs % 1000 != 0);
        const int       result    = ::poll(&entry, 1, static_cast<int>(za::min(timeoutMs, 2'147'483'647ll)));

        if (result != -1 || errno != EINTR)
            return result > 0;

        // A signal does not end the attempt. If the time runs out later, `getErrorStatus` must still see it as pending.
        errno = EINPROGRESS;
    }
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
    // Setup the timeout
    timeval time{};
    time.tv_sec  = static_cast<long>(timeoutUs / 1'000'000);
    time.tv_usec = static_cast<int>(timeoutUs % 1'000'000);

    return ::select(nfds,
                    static_cast<fd_set*>(readfds->asPtr()),
                    static_cast<fd_set*>(writefds->asPtr()),
                    static_cast<fd_set*>(exceptfds->asPtr()),
                    timeoutUs == 0ll ? nullptr : &time);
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


} // namespace za::priv
