#pragma once
// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Network/Export.hpp"

#include "Zancle/Network/Socket.hpp"
#include "Zancle/Network/SocketHandle.hpp"

#include "Zancle/String/StringView.hpp"

#include "Zancle/Container/Vector.hpp"

#include "Zancle/Chrono/Time.hpp"

#include "Zancle/Vocabulary/Optional.hpp"
#include "Zancle/Vocabulary/UniquePtr.hpp"

#include "Zancle/Base/IntTypes.hpp"
#include "Zancle/Base/SizeT.hpp"


////////////////////////////////////////////////////////////
// Forward declarations
////////////////////////////////////////////////////////////
namespace za
{
class TcpListener;
class IpAddress;
class Packet;
class Utf8String;
} // namespace za

namespace za
{
class String;
} // namespace za


namespace za
{
////////////////////////////////////////////////////////////
/// \brief Specialized socket using the TCP protocol
///
////////////////////////////////////////////////////////////
class ZA_NETWORK_API TcpSocket : public Socket
{
public:
    ////////////////////////////////////////////////////////////
    /// \brief TODO P1: docs
    ///
    ////////////////////////////////////////////////////////////
    using Byte = unsigned char;

    ////////////////////////////////////////////////////////////
    /// \brief TLS status codes that may be returned by TLS setup
    ///
    ////////////////////////////////////////////////////////////
    enum class TlsStatus
    {
        NotConnected,      //!< TCP connection not yet connected
        HandshakeStarted,  //!< TLS handshake has been started
        HandshakeComplete, //!< TLS handshake is complete, stream is encrypted
        Error              //!< An unexpected error happened
    };

    ////////////////////////////////////////////////////////////
    /// \brief Factory: create an unconnected TCP socket
    ///
    /// Creates the underlying OS handle and configures its
    /// blocking mode and TCP-specific options. The returned
    /// socket is ready to `connect` but is not yet connected.
    ///
    /// \param isBlocking Desired blocking state
    ///
    /// \return `TcpSocket` on success, `za::nullOpt` on failure
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] static za::Optional<TcpSocket> create(bool isBlocking);

    ////////////////////////////////////////////////////////////
    /// \brief Destructor
    ///
    ////////////////////////////////////////////////////////////
    ~TcpSocket();

    ////////////////////////////////////////////////////////////
    /// \brief Deleted copy constructor
    ///
    ////////////////////////////////////////////////////////////
    TcpSocket(const TcpSocket&) = delete;

    ////////////////////////////////////////////////////////////
    /// \brief Deleted copy assignment
    ///
    ////////////////////////////////////////////////////////////
    TcpSocket& operator=(const TcpSocket&) = delete;

    ////////////////////////////////////////////////////////////
    /// \brief Move constructor
    ///
    ////////////////////////////////////////////////////////////
    TcpSocket(TcpSocket&&) noexcept;

    ////////////////////////////////////////////////////////////
    /// \brief Move assignment
    ///
    ////////////////////////////////////////////////////////////
    TcpSocket& operator=(TcpSocket&&) noexcept;

    ////////////////////////////////////////////////////////////
    /// \brief Get the port to which the socket is bound locally
    ///
    /// If the socket is not connected, this function returns 0.
    ///
    /// \return Port to which the socket is bound
    ///
    /// \see `connect`, `getRemotePort`
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] unsigned short getLocalPort() const;

    ////////////////////////////////////////////////////////////
    /// \brief Get the address of the connected peer
    ///
    /// If the socket is not connected, this function returns
    /// an unset optional.
    ///
    /// \return Address of the remote peer
    ///
    /// \see `getRemotePort`
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] za::Optional<IpAddress> getRemoteAddress() const;

    ////////////////////////////////////////////////////////////
    /// \brief Get the port of the connected peer to which
    ///        the socket is connected
    ///
    /// If the socket is not connected, this function returns 0.
    ///
    /// \return Remote port to which the socket is connected
    ///
    /// \see `getRemoteAddress`
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] unsigned short getRemotePort() const;

    ////////////////////////////////////////////////////////////
    /// \brief Connect the socket to a remote peer
    ///
    /// In blocking mode, this function may take a while, especially
    /// if the remote peer is not reachable. The last parameter allows
    /// you to stop trying to connect after a given timeout.
    ///
    /// This function must be called only once per socket. To
    /// reconnect, construct a new `TcpSocket` via the factory.
    ///
    /// \param remoteAddress Address of the remote peer
    /// \param remotePort    Port of the remote peer
    /// \param timeout       Optional maximum time to wait
    ///
    /// \return Status code
    ///
    /// \see `disconnect`
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] Status connect(IpAddress remoteAddress, unsigned short remotePort, Time timeout = {});

    ////////////////////////////////////////////////////////////
    /// \brief Disconnect the socket from its remote peer
    ///
    /// This function gracefully closes the connection and
    /// invalidates the underlying OS handle. After calling
    /// `disconnect`, the socket must not be used further; to
    /// establish a new connection, construct a new `TcpSocket`
    /// via the factory.
    ///
    /// \see `connect`
    ///
    ////////////////////////////////////////////////////////////
    void disconnect();

    ////////////////////////////////////////////////////////////
    /// \brief Set up transport layer security as a client
    ///
    /// Once the TCP connection is connected, transport layer
    /// security can be set up.
    ///
    /// All the necessary cryptographic initialization will
    /// be performed when this function is called.
    ///
    /// If this function is called before the TCP connection is
    /// connected, it will return `TlsStatus::NotConnected` and
    /// must be called again once the TCP connection is connected.
    ///
    /// If this function started TLS setup but could not finish
    /// it within this call e.g. because this socket was set to
    /// non-blocking, it will return `TlsStatus::HandshakeStarted`
    /// and this function will have to be called repeatedly until
    /// `TlsStatus::HandshakeComplete` is returned. If this socket
    /// is blocking, `TlsStatus::HandshakeComplete` should be
    /// returned within the same function call if TLS setup was
    /// successful.
    ///
    /// If `TlsStatus::Error` is returned, something went wrong
    /// with TLS setup and the connection must be reconnected and
    /// TLS setup reattempted after it is connected again.
    ///
    /// If verification is enabled, this function verifies the peer
    /// using the system provided certificate store. If the peer
    /// does not have a certificate that was signed by a certificate
    /// authority i.e. a self-signed certificate, the entire certificate
    /// chain can be provided using the alternative overload.
    ///
    /// Servers that host multiple services under different names
    /// need to know which of those services we want to connect
    /// to in order to reply with the correct certificate chain.
    /// Server name indication (SNI) is used for this purpose. The
    /// hostname provided to this function is sent to the server
    /// if it supports SNI in order for it to return the corresponding
    /// certificate chain. The hostname is then used to verify the
    /// certificate chain that was returned by the server. If the
    /// server does not support SNI or only serves a single
    /// certificate chain, the hostname will only be used for
    /// verification.
    ///
    /// \param hostname   Hostname of the remote peer, used for verification
    /// \param verifyPeer `true` to enable peer verification, `false` to disable it
    ///
    /// \return TLS status code
    ///
    /// \see `setupTlsServer`
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] TlsStatus setupTlsClient(const za::Utf8String& hostname, bool verifyPeer = true);

    ////////////////////////////////////////////////////////////
    /// \brief Set up transport layer security as a client
    ///
    /// Once the TCP connection is connected, transport layer
    /// security can be set up.
    ///
    /// All the necessary cryptographic initialization will
    /// be performed when this function is called.
    ///
    /// If this function is called before the TCP connection is
    /// connected, it will return `TlsStatus::NotConnected` and
    /// must be called again once the TCP connection is connected.
    ///
    /// If this function started TLS setup but could not finish
    /// it within this call e.g. because this socket was set to
    /// non-blocking, it will return `TlsStatus::HandshakeStarted`
    /// and this function will have to be called repeatedly until
    /// `TlsStatus::HandshakeComplete` is returned. If this socket
    /// is blocking, `TlsStatus::HandshakeComplete` should be
    /// returned within the same function call if TLS setup was
    /// successful.
    ///
    /// If `TlsStatus::Error` is returned, something went wrong
    /// with TLS setup and the connection must be reconnected and
    /// TLS setup reattempted after it is connected again.
    ///
    /// Servers that host multiple services under different names
    /// need to know which of those services we want to connect
    /// to in order to reply with the correct certificate chain.
    /// Server name indication (SNI) is used for this purpose. The
    /// hostname provided to this function is sent to the server
    /// if it supports SNI in order for it to return the corresponding
    /// certificate chain. The hostname is then used to verify the
    /// certificate chain that was returned by the server. If the
    /// server does not support SNI or only serves a single
    /// certificate chain, the hostname will only be used for
    /// verification.
    ///
    /// When calling this overload, the certificate chain to verify
    /// the host with has to be provided. Verification is always
    /// enabled when calling this overload.
    ///
    /// The certificate data should be provided in PEM format.
    ///
    /// This overload is provided to prevent a const char* argument
    /// resulting in the `bool verifyPeer` overload being called
    /// instead of the `za::StringView` overload.
    ///
    /// \param hostname             Hostname of the remote peer, used for verification
    /// \param certificateChainData Null terminated string containing certificate chain data in PEM encoding
    ///
    /// \return TLS status code
    ///
    /// \see `setupTlsServer`
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] TlsStatus setupTlsClient(const za::Utf8String& hostname, const char* certificateChainData);

    ////////////////////////////////////////////////////////////
    /// \brief Set up transport layer security as a client
    ///
    /// Once the TCP connection is connected, transport layer
    /// security can be set up.
    ///
    /// All the necessary cryptographic initialization will
    /// be performed when this function is called.
    ///
    /// If this function is called before the TCP connection is
    /// connected, it will return `TlsStatus::NotConnected` and
    /// must be called again once the TCP connection is connected.
    ///
    /// If this function started TLS setup but could not finish
    /// it within this call e.g. because this socket was set to
    /// non-blocking, it will return `TlsStatus::HandshakeStarted`
    /// and this function will have to be called repeatedly until
    /// `TlsStatus::HandshakeComplete` is returned. If this socket
    /// is blocking, `TlsStatus::HandshakeComplete` should be
    /// returned within the same function call if TLS setup was
    /// successful.
    ///
    /// If `TlsStatus::Error` is returned, something went wrong
    /// with TLS setup and the connection must be reconnected and
    /// TLS setup reattempted after it is connected again.
    ///
    /// Servers that host multiple services under different names
    /// need to know which of those services we want to connect
    /// to in order to reply with the correct certificate chain.
    /// Server name indication (SNI) is used for this purpose. The
    /// hostname provided to this function is sent to the server
    /// if it supports SNI in order for it to return the corresponding
    /// certificate chain. The hostname is then used to verify the
    /// certificate chain that was returned by the server. If the
    /// server does not support SNI or only serves a single
    /// certificate chain, the hostname will only be used for
    /// verification.
    ///
    /// When calling this overload, the certificate chain to verify
    /// the host with has to be provided. Verification is always
    /// enabled when calling this overload.
    ///
    /// The certificate data can be provided in PEM or DER format.
    ///
    /// \param hostname             Hostname of the remote peer, used for verification
    /// \param certificateChainData Certificate chain data in PEM or DER encoding
    /// \param certificateChainSize Size of the certificate chain data
    ///
    /// \return TLS status code
    ///
    /// \see `setupTlsServer`
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] TlsStatus setupTlsClient(const za::Utf8String& hostname,
                                           const Byte*           certificateChainData,
                                           za::SizeT             certificateChainSize);

    ////////////////////////////////////////////////////////////
    /// \brief Set up transport layer security as a client
    ///
    /// Once the TCP connection is connected, transport layer
    /// security can be set up.
    ///
    /// All the necessary cryptographic initialization will
    /// be performed when this function is called.
    ///
    /// If this function is called before the TCP connection is
    /// connected, it will return `TlsStatus::NotConnected` and
    /// must be called again once the TCP connection is connected.
    ///
    /// If this function started TLS setup but could not finish
    /// it within this call e.g. because this socket was set to
    /// non-blocking, it will return `TlsStatus::HandshakeStarted`
    /// and this function will have to be called repeatedly until
    /// `TlsStatus::HandshakeComplete` is returned. If this socket
    /// is blocking, `TlsStatus::HandshakeComplete` should be
    /// returned within the same function call if TLS setup was
    /// successful.
    ///
    /// If `TlsStatus::Error` is returned, something went wrong
    /// with TLS setup and the connection must be reconnected and
    /// TLS setup reattempted after it is connected again.
    ///
    /// Servers that host multiple services under different names
    /// need to know which of those services we want to connect
    /// to in order to reply with the correct certificate chain.
    /// Server name indication (SNI) is used for this purpose. The
    /// hostname provided to this function is sent to the server
    /// if it supports SNI in order for it to return the corresponding
    /// certificate chain. The hostname is then used to verify the
    /// certificate chain that was returned by the server. If the
    /// server does not support SNI or only serves a single
    /// certificate chain, the hostname will only be used for
    /// verification.
    ///
    /// When calling this overload, the certificate chain to verify
    /// the host with has to be provided. Verification is always
    /// enabled when calling this overload.
    ///
    /// The certificate data should be provided in PEM format.
    ///
    /// \param hostname             Hostname of the remote peer, used for verification
    /// \param certificateChainData Certificate chain data in PEM encoding
    ///
    /// \return TLS status code
    ///
    /// \see `setupTlsServer`
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] TlsStatus setupTlsClient(const za::Utf8String& hostname, za::StringView certificateChainData);

    ////////////////////////////////////////////////////////////
    /// \brief Set up transport layer security as a server
    ///
    /// Once the TCP connection is connected, transport layer
    /// security can be set up.
    ///
    /// All the necessary cryptographic initialization will
    /// be performed when this function is called.
    ///
    /// If this function is called before the TCP connection is
    /// connected, it will return `TlsStatus::NotConnected` and
    /// must be called again once the TCP connection is connected.
    ///
    /// If this function started TLS setup but could not finish
    /// it within this call e.g. because this socket was set to
    /// non-blocking, it will return `TlsStatus::HandshakeStarted`
    /// and this function will have to be called repeatedly until
    /// `TlsStatus::HandshakeComplete` is returned. If this socket
    /// is blocking, `TlsStatus::HandshakeComplete` should be
    /// returned within the same function call if TLS setup was
    /// successful.
    ///
    /// If `TlsStatus::Error` is returned, something went wrong
    /// with TLS setup and the connection must be disconnected.
    /// The client must reconnect and reattempt TLS setup again.
    ///
    /// As a server, a certificate chain as well as a private key
    /// must be provided.
    ///
    /// The certificate and private key data can be provided in
    /// PEM or DER format.
    ///
    /// If the private key is secured by a password, the password
    /// must be provided.
    ///
    /// \param certificateChainData   Certificate chain data in PEM or DER encoding
    /// \param certificateChainSize   Size of the certificate chain data
    /// \param privateKeyData         Private key data in PEM or DER encoding
    /// \param privateKeySize         Size of the private key data
    /// \param privateKeyPasswordData Private key password data
    /// \param privateKeyPasswordSize Size of the private key password data
    ///
    /// \return TLS status code
    ///
    /// \see `setupTlsClient`
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] TlsStatus setupTlsServer(
        const Byte* certificateChainData,
        za::SizeT   certificateChainSize,
        const Byte* privateKeyData,
        za::SizeT   privateKeySize,
        const Byte* privateKeyPasswordData,
        za::SizeT   privateKeyPasswordSize);

    ////////////////////////////////////////////////////////////
    /// \brief Set up transport layer security as a server
    ///
    /// Once the TCP connection is connected, transport layer
    /// security can be set up.
    ///
    /// All the necessary cryptographic initialization will
    /// be performed when this function is called.
    ///
    /// If this function is called before the TCP connection is
    /// connected, it will return `TlsStatus::NotConnected` and
    /// must be called again once the TCP connection is connected.
    ///
    /// If this function started TLS setup but could not finish
    /// it within this call e.g. because this socket was set to
    /// non-blocking, it will return `TlsStatus::HandshakeStarted`
    /// and this function will have to be called repeatedly until
    /// `TlsStatus::HandshakeComplete` is returned. If this socket
    /// is blocking, `TlsStatus::HandshakeComplete` should be
    /// returned within the same function call if TLS setup was
    /// successful.
    ///
    /// If `TlsStatus::Error` is returned, something went wrong
    /// with TLS setup and the connection must be disconnected.
    /// The client must reconnect and reattempt TLS setup again.
    ///
    /// As a server, a certificate chain as well as a private key
    /// must be provided.
    ///
    /// The certificate and private key data should be provided in
    /// PEM format.
    ///
    /// If the private key is secured by a password, the password
    /// must be provided.
    ///
    /// \param certificateChainData   Certificate chain data in PEM encoding
    /// \param privateKeyData         Private key data in PEM encoding
    /// \param privateKeyPasswordData Private key password if required
    ///
    /// \return TLS status code
    ///
    /// \see `setupTlsClient`
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] TlsStatus setupTlsServer(za::StringView certificateChainData,
                                           za::StringView privateKeyData,
                                           za::StringView privateKeyPasswordData = "");

    ////////////////////////////////////////////////////////////
    /// \brief Get the name of the TLS ciphersuite currently in use
    ///
    /// \return TLS ciphersuite currently in use or `za::nullOpt` if TLS is not set up
    ///
    /// \see `setupTlsClient`, `setupTlsServer`
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] za::Optional<za::String> getCurrentCiphersuiteName() const;

    ////////////////////////////////////////////////////////////
    /// \brief Send raw data to the remote peer
    ///
    /// To be able to handle partial sends over non-blocking
    /// sockets, use the `send(const void*, za::SizeT, za::SizeT&)`
    /// overload instead.
    /// This function will fail if the socket is not connected.
    ///
    /// \param data Pointer to the sequence of bytes to send
    /// \param size Number of bytes to send
    ///
    /// \return Status code
    ///
    /// \see `receive`
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] Status send(const void* data, za::SizeT size);

    ////////////////////////////////////////////////////////////
    /// \brief Send raw data to the remote peer
    ///
    /// This function will fail if the socket is not connected.
    ///
    /// In non-blocking mode, `za::Socket::Status::Partial` means that
    /// only the first `sent` bytes (possibly none) were sent. The next
    /// call must continue with the byte after them, and can offer more
    /// or less data than this one. With TLS, do not skip a message of
    /// which nothing was sent: its first bytes (up to 16 KB) can already
    /// be encrypted, and then the peer gets them anyway.
    ///
    /// \param data Pointer to the sequence of bytes to send
    /// \param size Number of bytes to send
    /// \param sent The number of bytes sent will be written here
    ///
    /// \return Status code
    ///
    /// \see `receive`
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] Status send(const void* data, za::SizeT size, za::SizeT& sent);

    ////////////////////////////////////////////////////////////
    /// \brief Receive raw data from the remote peer
    ///
    /// In blocking mode, this function will wait until some
    /// bytes are actually received.
    /// This function will fail if the socket is not connected.
    ///
    /// \param data     Pointer to the array to fill with the received bytes
    /// \param size     Maximum number of bytes that can be received
    /// \param received This variable is filled with the actual number of bytes received
    ///
    /// \return Status code
    ///
    /// \see `send`
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] Status receive(void* data, za::SizeT size, za::SizeT& received);

    ////////////////////////////////////////////////////////////
    /// \brief Send a formatted packet of data to the remote peer
    ///
    /// In non-blocking mode, if this function returns `za::Socket::Status::Partial`,
    /// you \em must retry sending the same unmodified packet before sending
    /// anything else in order to guarantee the packet arrives at the remote
    /// peer uncorrupted. Retry until the result is `za::Socket::Status::Done`:
    /// `za::Socket::Status::NotReady` only means that no progress was made.
    /// This function will fail if the socket is not connected.
    ///
    /// \param packet Packet to send
    ///
    /// \return Status code
    ///
    /// \see `receive`
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] Status send(Packet& packet);

    ////////////////////////////////////////////////////////////
    /// \brief Receive a formatted packet of data from the remote peer
    ///
    /// In blocking mode, this function will wait until the whole packet
    /// has been received.
    /// This function will fail if the socket is not connected.
    ///
    /// \param packet Packet to fill with the received data
    ///
    /// \return Status code
    ///
    /// \see `send`
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] Status receive(Packet& packet);

private:
    friend class TcpListener;

    ////////////////////////////////////////////////////////////
    /// \brief Private constructor used by the factory and by
    ///        `TcpListener::accept`
    ///
    /// \param handle     Valid OS-level socket handle
    /// \param isBlocking Current blocking state of the handle
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] TcpSocket(SocketHandle handle, bool isBlocking);

    ////////////////////////////////////////////////////////////
    /// \brief Structure holding the data of a pending packet
    ///
    ////////////////////////////////////////////////////////////
    struct PendingPacket
    {
        za::U32          size{};         //!< Data of packet size
        za::SizeT        sizeReceived{}; //!< Number of size bytes received so far
        za::Vector<Byte> data;           //!< Data of the packet
    };

    ////////////////////////////////////////////////////////////
    // Member data
    ////////////////////////////////////////////////////////////
    struct Impl;                // TODO P1: review impl
    za::UniquePtr<Impl> m_impl; //!< Implementation details

    za::SizeT        m_sentBytes{};
    const Packet*    m_sendingPacket{};   //!< Identity only. Retries must use the same packet.
    PendingPacket    m_pendingPacket;     //!< Temporary data of the packet currently being received
    za::Vector<Byte> m_blockToSendBuffer; //!< Buffer used to prepare data being sent from the socket
};

} // namespace za


////////////////////////////////////////////////////////////
/// \class za::TcpSocket
/// \ingroup network
///
/// TCP is a connected protocol, which means that a TCP
/// socket can only communicate with the host it is connected
/// to. It can't send or receive anything if it is not connected.
///
/// The TCP protocol is reliable but adds a slight overhead.
/// It ensures that your data will always be received in order
/// and without errors (no data corrupted, lost or duplicated).
///
/// When a socket is connected to a remote host, you can
/// retrieve information about this host with the
/// `getRemoteAddress` and `getRemotePort` functions. You can
/// also get the local port to which the socket is bound
/// (which is automatically chosen when the socket is connected),
/// with the getLocalPort function.
///
/// Sending and receiving data can use either the low-level
/// or the high-level functions. The low-level functions
/// process a raw sequence of bytes, and cannot ensure that
/// one call to Send will exactly match one call to Receive
/// at the other end of the socket.
///
/// The high-level interface uses packets (see `za::Packet`),
/// which are easier to use and provide more safety regarding
/// the data that is exchanged. You can look at the `za::Packet`
/// class to get more details about how they work.
///
/// The socket is automatically disconnected when it is destroyed,
/// but if you want to explicitly close the connection while
/// the socket instance is still alive, you can call disconnect.
///
/// Usage example:
/// \code
/// // ----- The client -----
///
/// // Create a socket and connect it to 192.168.1.50 on port 55001
/// auto socket = za::TcpSocket::create(/* isBlocking */ true).value();
/// if (socket.connect(za::IpAddress(192, 168, 1, 50), 55001) != za::Socket::Status::Done)
///     return;
///
/// // Send a message to the connected host
/// constexpr za::StringView message = "Hi, I am a client";
/// if (socket.send(message.data(), message.size()) != za::Socket::Status::Done)
///     return;
///
/// // Receive an answer from the server
/// char buffer[1024];
/// za::SizeT received = 0;
/// if (socket.receive(buffer, sizeof(buffer), received) == za::Socket::Status::Done)
///     za::printLn("The server said: {}", za::StringView{buffer, received});
///
/// // ----- The server -----
///
/// // Create a listener that waits for incoming connections on port 55001
/// auto listener = za::TcpListener::create(55001, /* isBlocking */ true).value();
///
/// // Wait for a connection
/// auto result = listener.accept();
/// if (result.status != za::Socket::Status::Done)
///     return;
///
/// za::TcpSocket& socket = *result.socket;
///
/// // The client can already be gone
/// if (const auto address = socket.getRemoteAddress(); address.hasValue())
///     za::printLn("New client connected: {}", za::IpAddressUtils::toString(*address));
///
/// // Receive a message from the client
/// char buffer[1024];
/// za::SizeT received = 0;
/// if (socket.receive(buffer, sizeof(buffer), received) == za::Socket::Status::Done)
///     za::printLn("The client said: {}", za::StringView{buffer, received});
///
/// // Send an answer
/// constexpr za::StringView message = "Welcome, client";
/// if (socket.send(message.data(), message.size()) != za::Socket::Status::Done)
///     return;
/// \endcode
///
/// \see `za::Socket`, `za::UdpSocket`, `za::Packet`
///
////////////////////////////////////////////////////////////
