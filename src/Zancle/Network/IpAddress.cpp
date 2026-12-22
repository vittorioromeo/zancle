// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Network/IpAddress.hpp"

#include "Zancle/Network/SocketHandle.hpp"
#include "Zancle/Network/SocketImpl.hpp"

#include "Zancle/Err/Err.hpp"

#include "Zancle/Vocabulary/Optional.hpp"

#include "Zancle/Base/IntTypes.hpp"


namespace za
{
////////////////////////////////////////////////////////////
// `constinit`, because the initializers of static objects in other files can use them
constinit const IpAddress IpAddress::Any(0, 0, 0, 0);
constinit const IpAddress IpAddress::LocalHost(127, 0, 0, 1);
constinit const IpAddress IpAddress::Broadcast(255, 255, 255, 255);


////////////////////////////////////////////////////////////
za::U32 IpAddress::toInteger() const
{
    return m_address;
}


////////////////////////////////////////////////////////////
za::Optional<IpAddress> IpAddress::getLocalAddress()
{
    // The method here is to connect a UDP socket to a public ip,
    // and get the local socket address with the getsockname function.
    // UDP connection will not send anything to the network, so this function won't cause any overhead.

    // Create the socket
    const SocketHandle sock = priv::SocketImpl::udpSocket();
    if (sock == priv::SocketImpl::invalidSocket())
    {
        priv::errMsg("Failed to retrieve local address (invalid socket)");
        return za::nullOpt;
    }

    // Connect the socket to a public ip (here 1.1.1.1) on any
    // port. This will give the local address of the network interface
    // used for default routing which is usually what we want.
    priv::SockAddrIn address = priv::SocketImpl::createAddress(0x01'01'01'01, 9);
    if (!priv::SocketImpl::connect(sock, address))
    {
        priv::SocketImpl::close(sock);

        priv::errMsg("Failed to retrieve local address (socket connection failure)");
        return za::nullOpt;
    }

    // Get the local address of the socket connection
    auto size = address.size();
    if (!priv::SocketImpl::getSockName(sock, address, size))
    {
        priv::SocketImpl::close(sock);

        priv::errMsg("Failed to retrieve local address (socket local address retrieval failure)");
        return za::nullOpt;
    }

    // Close the socket
    priv::SocketImpl::close(sock);

    // Finally build the IP address
    return za::makeOptional<IpAddress>(priv::SocketImpl::networkToHost(address.sAddr()));
}

} // namespace za
