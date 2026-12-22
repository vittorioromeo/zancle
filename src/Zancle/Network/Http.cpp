// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Network/Http.hpp"

#include "Zancle/Network/IpAddress.hpp"
#include "Zancle/Network/IpAddressUtils.hpp"
#include "Zancle/Network/Socket.hpp"
#include "Zancle/Network/TcpSocket.hpp"

#include "Zancle/Err/Err.hpp"

#include "Zancle/Scn/Scn.hpp"
#include "Zancle/Scn/ScnString.hpp"
#include "Zancle/Scn/ScnStringSource.hpp"

#include "Zancle/Fmt/Fmt.hpp"
#include "Zancle/Fmt/FmtToString.hpp"

#include "Zancle/IO/IO.hpp"

#include "Zancle/String/FromChars.hpp"
#include "Zancle/String/String.hpp"
#include "Zancle/String/StringView.hpp"
#include "Zancle/String/Utf8String.hpp"

#include "Zancle/Chrono/Time.hpp"

#include "Zancle/Vocabulary/Optional.hpp"
#include "Zancle/Vocabulary/Radix.hpp"

#include "Zancle/Base/SizeT.hpp"

#include <map>


namespace
{
////////////////////////////////////////////////////////////
[[nodiscard, gnu::const]] char toLower(const char c)
{
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + ('a' - 'A')) : c;
}


////////////////////////////////////////////////////////////
[[nodiscard]] za::String toLower(za::String str)
{
    for (char& c : str)
        c = toLower(c);

    return str;
}


////////////////////////////////////////////////////////////
[[nodiscard, gnu::pure]] bool stringViewLowercaseEq(const za::StringView a, const za::StringView b)
{
    if (a.size() != b.size())
        return false;

    for (za::SizeT i = 0; i < a.size(); ++i)
        if (toLower(a[i]) != toLower(b[i]))
            return false;

    return true;
}


////////////////////////////////////////////////////////////
using FieldTable = std::map<za::String, za::String>; // Use an ordered map for predictable payloads


////////////////////////////////////////////////////////////
void parseFields(za::ScnStringSource& scanner, FieldTable& fields)
{
    za::String line;
    while (za::scnReadLine(scanner, line) && !line.empty() && line != "\r")
    {
        const auto lineView = line.toStringView();

        const auto pos = lineView.find(':');
        if (pos == za::StringView::nPos)
            continue;

        // Extract the field name and its value
        const auto field = za::String{lineView.substrByPosLen(0, pos)};
        auto       value = lineView.substrByPosLen(pos + 1);

        // The whitespace around the value is optional and not a part of it (this includes the '\r' of CRLF line endings)
        while (!value.empty() && za::scnIsWhitespace(value.front()))
            value.removePrefix(1);

        while (!value.empty() && za::scnIsWhitespace(value.back()))
            value.removeSuffix(1);

        // Add the field
        fields[toLower(field)] = za::String{value};
    }
}


////////////////////////////////////////////////////////////
/// \brief Check if a part of the header contains a line break, which would let it add header lines of its own
///
////////////////////////////////////////////////////////////
[[nodiscard]] bool hasLineBreakInHeader(const FieldTable& fields, const za::String& uri)
{
    const auto hasLineBreak = [](const za::String& str)
    { return str.toStringView().findFirstOf("\r\n") != za::StringView::nPos; };

    if (hasLineBreak(uri))
        return true;

    for (const auto& [fieldKey, fieldValue] : fields)
        if (hasLineBreak(fieldKey) || hasLineBreak(fieldValue))
            return true;

    return false;
}


////////////////////////////////////////////////////////////
/// \brief Prepare the final request to send to the server
///
/// This is used internally by Http before sending the
/// request to the web server.
///
/// \return String containing the request, ready to be sent
///
////////////////////////////////////////////////////////////
[[nodiscard]] za::String prepareRequest(
    const FieldTable&               fields,
    const za::Http::Request::Method method,
    const za::String&               uri,
    const unsigned int              majorVersion,
    const unsigned int              minorVersion,
    const za::String&               body)
{
    // Convert the method to its string representation
    const char* methodStr = "";
    switch (method)
    {
        case za::Http::Request::Method::Get:
            methodStr = "GET";
            break;
        case za::Http::Request::Method::Post:
            methodStr = "POST";
            break;
        case za::Http::Request::Method::Head:
            methodStr = "HEAD";
            break;
        case za::Http::Request::Method::Put:
            methodStr = "PUT";
            break;
        case za::Http::Request::Method::Delete:
            methodStr = "DELETE";
            break;
    }

    // Request line
    za::String request;
    (void)za::fmtTo(request, "{} {} HTTP/{}.{}\r\n", methodStr, uri, majorVersion, minorVersion);

    // Fields, blank line, body
    for (const auto& [fieldKey, fieldValue] : fields)
        (void)za::fmtTo(request, "{}: {}\r\n", fieldKey, fieldValue);

    request += "\r\n";
    request += body;

    return request;
}

} // namespace


namespace za
{
////////////////////////////////////////////////////////////
struct Http::Request::Impl
{
    FieldTable   fields;          //!< Fields of the header associated to their value
    Method       method;          //!< Method to use for the request
    za::String   uri;             //!< Target URI of the request
    unsigned int majorVersion{1}; //!< Major HTTP version
    unsigned int minorVersion{};  //!< Minor HTTP version
    za::String   body;            //!< Body of the request

    explicit Impl(Method theMethod) : method(theMethod)
    {
    }
};


////////////////////////////////////////////////////////////
Http::Request::Request(const za::String& uri, Method method, const za::String& body) : m_impl(method)
{
    setUri(uri);
    setBody(body);
}


////////////////////////////////////////////////////////////
Http::Request::Request(const za::String& uri, Method method) : Http::Request::Request(uri, method, "")
{
}


////////////////////////////////////////////////////////////
Http::Request::Request(const za::String& uri) : Http::Request::Request(uri, Method::Get, "")
{
}


////////////////////////////////////////////////////////////
Http::Request::Request() : Http::Request::Request("/", Method::Get, "")
{
}


////////////////////////////////////////////////////////////
Http::Request::~Request()                                   = default;
Http::Request::Request(const Request&)                      = default;
Http::Request& Http::Request::operator=(const Request&)     = default;
Http::Request::Request(Request&&) noexcept                  = default;
Http::Request& Http::Request::operator=(Request&&) noexcept = default;


////////////////////////////////////////////////////////////
void Http::Request::setField(const za::String& field, const za::String& value)
{
    m_impl->fields[toLower(field)] = value;
}


////////////////////////////////////////////////////////////
void Http::Request::setMethod(Http::Request::Method method)
{
    m_impl->method = method;
}


////////////////////////////////////////////////////////////
void Http::Request::setUri(const za::String& uri)
{
    m_impl->uri = uri;

    // Make sure it starts with a '/'
    if (m_impl->uri.empty() || (m_impl->uri[0] != '/'))
        m_impl->uri.insert(0u, '/');
}


////////////////////////////////////////////////////////////
void Http::Request::setHttpVersion(unsigned int major, unsigned int minor)
{
    m_impl->majorVersion = major;
    m_impl->minorVersion = minor;
}


////////////////////////////////////////////////////////////
void Http::Request::setBody(const za::String& body)
{
    m_impl->body = body;
}


////////////////////////////////////////////////////////////
bool Http::Request::hasField(const za::String& field) const
{
    return m_impl->fields.contains(toLower(field));
}


////////////////////////////////////////////////////////////
struct Http::Response::Impl
{
    FieldTable   fields;                           //!< Fields of the header
    Status       status{Status::ConnectionFailed}; //!< Status code
    unsigned int majorVersion{};                   //!< Major HTTP version
    unsigned int minorVersion{};                   //!< Minor HTTP version
    za::String   body;                             //!< Body of the response
};


////////////////////////////////////////////////////////////
Http::Response::Response() = default;


////////////////////////////////////////////////////////////
Http::Response::~Response()                                    = default;
Http::Response::Response(const Response&)                      = default;
Http::Response& Http::Response::operator=(const Response&)     = default;
Http::Response::Response(Response&&) noexcept                  = default;
Http::Response& Http::Response::operator=(Response&&) noexcept = default;


////////////////////////////////////////////////////////////
const za::String& Http::Response::getField(const za::String& field) const
{
    if (const auto it = m_impl->fields.find(toLower(field)); it != m_impl->fields.end())
        return it->second;

    static const za::String empty;
    return empty;
}


////////////////////////////////////////////////////////////
Http::Response::Status Http::Response::getStatus() const
{
    return m_impl->status;
}


////////////////////////////////////////////////////////////
unsigned int Http::Response::getMajorHttpVersion() const
{
    return m_impl->majorVersion;
}


////////////////////////////////////////////////////////////
unsigned int Http::Response::getMinorHttpVersion() const
{
    return m_impl->minorVersion;
}


////////////////////////////////////////////////////////////
const za::String& Http::Response::getBody() const
{
    return m_impl->body;
}


////////////////////////////////////////////////////////////
void Http::Response::parse(const za::String& data)
{
    za::ScnStringSource scanner{data.toStringView()};

    // Any number of interim responses (1xx) can precede the final one. After 101, the server uses another protocol.
    int status = 0;
    do
    {
        m_impl->fields.clear();

        // Extract the HTTP version from the first line
        za::String version;
        if (za::scnInto(scanner, version))
        {
            const auto prefix = version.substrByPosLen(0u, 5u);

            if ((version.size() >= 8) && (version[6] == '.') && (stringViewLowercaseEq(prefix, "http/")) &&
                priv::isDigit(version[5]) && priv::isDigit(version[7]))
            {
                m_impl->majorVersion = static_cast<unsigned int>(version[5] - '0');
                m_impl->minorVersion = static_cast<unsigned int>(version[7] - '0');
            }
            else
            {
                // Invalid HTTP version
                m_impl->status = Status::InvalidResponse;
                return;
            }
        }

        // Extract the status code from the first line
        if (!za::scnInto(scanner, status))
        {
            // Invalid status code
            m_impl->status = Status::InvalidResponse;
            return;
        }

        m_impl->status = static_cast<Status>(status);

        // Ignore the end of the first line
        za::scnSkipPast(scanner, '\n');

        // Parse the other lines, which contain fields, one by one
        parseFields(scanner, m_impl->fields);
    } while (status >= 100 && status < 200 && status != 101);

    m_impl->body.clear();

    // Determine whether the transfer is chunked, which is always the last encoding of the list
    auto lastEncoding = getField("transfer-encoding").toStringView();
    lastEncoding.removePrefix(lastEncoding.findLastOf(',') + 1); // `nPos + 1` is 0

    while (!lastEncoding.empty() && za::scnIsWhitespace(lastEncoding.front()))
        lastEncoding.removePrefix(1);

    if (!stringViewLowercaseEq(lastEncoding, "chunked"))
    {
        // The body is whatever remains
        m_impl->body = scanner.remaining();
    }
    else
    {
        // Chunked - have to read chunk by chunk
        za::SizeT length = 0;

        // Read all chunks, identified by a chunk-size not being 0
        while (za::scnRadix(scanner, length, za::Radix::Hex) && length != 0u)
        {
            // Drop the rest of the line (chunk-extension)
            za::scnSkipPast(scanner, '\n');

            // Copy the actual content data
            const auto chunk = scanner.remaining().substrByPosLen(0u, length);
            m_impl->body.append(chunk);
            scanner.advance(chunk.size());
        }

        // Drop the rest of the line (chunk-extension)
        za::scnSkipPast(scanner, '\n');

        // Read all trailers (if present)
        parseFields(scanner, m_impl->fields);
    }
}


////////////////////////////////////////////////////////////
struct Http::Impl
{
    za::Optional<IpAddress> host;         //!< Web host address
    za::String              hostName;     //!< Web host name
    unsigned short          port{0u};     //!< Port used for connection with host
    bool                    https{false}; //!< Use HTTPS
};


////////////////////////////////////////////////////////////
Http::Http() = default;


////////////////////////////////////////////////////////////
Http::~Http() = default;


////////////////////////////////////////////////////////////
Http::Http(const za::String& host, unsigned short port)
{
    setHost(host, port);
}


////////////////////////////////////////////////////////////
bool Http::setHost(const za::String& host, unsigned short port)
{
    // Check the protocol
    if (stringViewLowercaseEq(host.substrByPosLen(0u, 7u), "http://"))
    {
        // HTTP protocol
        m_impl->hostName = host.substrByPosLen(7u);
        m_impl->port     = (port != 0 ? port : 80);
        m_impl->https    = false;
    }
    else if (stringViewLowercaseEq(host.substrByPosLen(0u, 8u), "https://"))
    {
        // HTTPS protocol
        m_impl->hostName = host.substrByPosLen(8u);
        m_impl->port     = (port != 0 ? port : 443);
        m_impl->https    = true;
    }
    else
    {
        // Undefined protocol - use HTTP
        m_impl->hostName = host;
        m_impl->port     = (port != 0 ? port : 80);
        m_impl->https    = false;
    }

    // Remove any trailing '/' from the host name
    if (!m_impl->hostName.empty() && (m_impl->hostName.back() == '/'))
        m_impl->hostName.erase(m_impl->hostName.size() - 1);

    m_impl->host = IpAddressUtils::resolve(m_impl->hostName);
    return m_impl->host.hasValue();
}


////////////////////////////////////////////////////////////
Http::Response Http::sendRequest(const Http::Request& request, Time timeout, const bool verifyServer)
{
    // First make sure that the request is valid -- add missing mandatory fields
    Request toSend(request);

    if (!toSend.hasField("From"))
        toSend.setField("From", "user@zancle.org");

    if (!toSend.hasField("User-Agent"))
        toSend.setField("User-Agent", "libzancle-network/3.x");

    if (!toSend.hasField("Host"))
    {
        // The port is a part of the value, unless it is the default one of the protocol (RFC 9110, 7.2)
        const bool isDefaultPort = m_impl->port == (m_impl->https ? 443 : 80);
        toSend.setField("Host", isDefaultPort ? m_impl->hostName : za::fmtToString("{}:{}", m_impl->hostName, m_impl->port));
    }

    if (!toSend.hasField("Content-Length"))
        toSend.setField("Content-Length", za::fmtToString("{}", toSend.m_impl->body.size()));

    if ((toSend.m_impl->method == Request::Method::Post) && !toSend.hasField("Content-Type"))
        toSend.setField("Content-Type", "application/x-www-form-urlencoded");

    if ((toSend.m_impl->majorVersion * 10 + toSend.m_impl->minorVersion >= 11) && !toSend.hasField("Connection"))
        toSend.setField("Connection", "close");

    // Prepare the response
    Response received;

    if (hasLineBreakInHeader(toSend.m_impl->fields, toSend.m_impl->uri))
    {
        priv::errMsg("Failed to send HTTP request: its URI or one of its fields contains a line break");
        received.m_impl->status = Response::Status::BadRequest;
        return received;
    }

    if (!m_impl->host.hasValue())
        return received;

    // Create a fresh socket for this request
    auto connectionOpt = TcpSocket::create(/* isBlocking */ true);
    if (!connectionOpt.hasValue())
        return received;

    auto& connection = *connectionOpt;

    // Connect the socket to the host
    if (connection.connect(*m_impl->host, m_impl->port, timeout) != Socket::Status::Done)
        return received;

    if (m_impl->https &&
        (connection.setupTlsClient(m_impl->hostName, verifyServer) != TcpSocket::TlsStatus::HandshakeComplete))
    {
        connection.disconnect();
        return received;
    }

    // Convert the request to string and send it through the connected socket
    const za::String requestStr = prepareRequest(toSend.m_impl->fields,
                                                 toSend.m_impl->method,
                                                 toSend.m_impl->uri,
                                                 toSend.m_impl->majorVersion,
                                                 toSend.m_impl->minorVersion,
                                                 toSend.m_impl->body);

    if (!requestStr.empty())
    {
        // Send it through the socket
        if (connection.send(requestStr.cStr(), requestStr.size()) == Socket::Status::Done)
        {
            // Wait for the server's response
            za::String receivedStr;
            za::SizeT  size = 0;
            char       buffer[1024];

            // When the HTTPS connection makes use of TLS 1.3 new session ticket
            // messages can be received by the client from the server at any time
            // When these messages are received the receive function will return Socket::Status::Partial
            // In this case We just continue to call receive until actual payload
            // data is available, the connection is closed or an error occurs
            auto result = connection.receive(buffer, sizeof(buffer), size);

            while ((result == Socket::Status::Done) || (result == Socket::Status::Partial))
            {
                // Only append payload data when it has been completely received
                if (result == Socket::Status::Done)
                    receivedStr.append(buffer, size);

                result = connection.receive(buffer, sizeof(buffer), size);
            }

            // Build the Response object from the received data
            received.parse(receivedStr);
        }
    }

    connection.disconnect();
    return received;
}

} // namespace za
