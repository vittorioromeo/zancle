// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Network/Ftp.hpp"

#include "Zancle/Config.hpp"

#include "Zancle/Network/IpAddress.hpp"
#include "Zancle/Network/Socket.hpp"
#include "Zancle/Network/TcpSocket.hpp"

#include "Zancle/IO/IO.hpp"
#include "Zancle/IO/Path.hpp"

#include "Zancle/Err/Err.hpp"

#include "Zancle/Scn/Scn.hpp"
#include "Zancle/Scn/ScnString.hpp"
#include "Zancle/Scn/ScnStringSource.hpp"

#include "Zancle/String/String.hpp"
#include "Zancle/String/StringView.hpp"

#include "Zancle/Container/Vector.hpp"

#include "Zancle/Chrono/Time.hpp"

#include "Zancle/Vocabulary/Optional.hpp"
#include "Zancle/Vocabulary/Span.hpp"

#include "Zancle/Base/Assert.hpp"
#include "Zancle/Base/IntTypes.hpp"
#include "Zancle/Base/Macros.hpp"
#include "Zancle/Base/SizeT.hpp"


namespace
{
////////////////////////////////////////////////////////////
/// \brief Convert the path of a file on the server to the form that is sent to it
///
/// The separator is `/` whatever system the client runs on, but joining
/// paths on Windows inserts `\`.
///
////////////////////////////////////////////////////////////
[[nodiscard]] za::String toRemotePath(const za::Path& path)
{
    auto result = path.to<za::String>();

#ifdef ZA_SYSTEM_WINDOWS
    for (char& c : result)
        if (c == '\\')
            c = '/';
#endif

    return result;
}


////////////////////////////////////////////////////////////
/// \brief Check that `text` can be sent as a part of a command: what follows a line break would be another command
///
////////////////////////////////////////////////////////////
[[nodiscard]] bool canBeSent(const za::StringView text)
{
    if (text.findFirstOf("\r\n") == za::StringView::nPos)
        return true;

    za::priv::errMsg("Failed to send FTP command: it contains a line break");
    return false;
}

} // namespace


namespace za
{
////////////////////////////////////////////////////////////
class Ftp::DataChannel
{
public:
    ////////////////////////////////////////////////////////////
    explicit DataChannel(Ftp& owner);

    ////////////////////////////////////////////////////////////
    /// \brief Deleted copy constructor
    ///
    ////////////////////////////////////////////////////////////
    DataChannel(const DataChannel&) = delete;

    ////////////////////////////////////////////////////////////
    /// \brief Deleted copy assignment
    ///
    ////////////////////////////////////////////////////////////
    DataChannel& operator=(const DataChannel&) = delete;

    ////////////////////////////////////////////////////////////
    Ftp::Response open(Ftp::TransferMode mode);

    ////////////////////////////////////////////////////////////
    /// \brief Send the whole contents of `stream`, then close the channel
    ///
    /// \return `false` if some of the data was lost
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] bool send(auto& stream);

    ////////////////////////////////////////////////////////////
    /// \brief Write everything that the server sends to `stream`, then close the channel
    ///
    /// \return `false` if some of the data was lost
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] bool receive(auto& stream);

    ////////////////////////////////////////////////////////////
    void close();

private:
    ////////////////////////////////////////////////////////////
    // Member data
    ////////////////////////////////////////////////////////////
    Ftp&                    m_ftp;        //!< Reference to the owner Ftp instance
    za::Optional<TcpSocket> m_dataSocket; //!< Socket used for data transfers (created in `open`)
};


////////////////////////////////////////////////////////////
struct Ftp::Response::Impl
{
    Status     status;  //!< Status code returned from the server
    za::String message; //!< Last message received from the server
};


////////////////////////////////////////////////////////////
Ftp::Response::Response(Status code, za::StringView message) : m_impl{code, message.to<za::String>()}
{
}


////////////////////////////////////////////////////////////
Ftp::Response::~Response()                                   = default;
Ftp::Response::Response(const Response&)                     = default;
Ftp::Response& Ftp::Response::operator=(const Response&)     = default;
Ftp::Response::Response(Response&&) noexcept                 = default;
Ftp::Response& Ftp::Response::operator=(Response&&) noexcept = default;


////////////////////////////////////////////////////////////
bool Ftp::Response::isOk() const
{
    return static_cast<int>(m_impl->status) < 400;
}


////////////////////////////////////////////////////////////
Ftp::Response::Status Ftp::Response::getStatus() const
{
    return m_impl->status;
}


////////////////////////////////////////////////////////////
za::StringView Ftp::Response::getMessage() const
{
    return m_impl->message;
}


////////////////////////////////////////////////////////////
Ftp::DirectoryResponse::DirectoryResponse(const Ftp::Response& response) : Ftp::Response(response)
{
    if (isOk())
    {
        // Extract the directory from the server response: it is between quotation marks, and those inside of it are doubled
        const za::StringView message = getMessage();
        za::String           directory;

        // Without quotation marks, take the whole message (`nPos + 1` is 0)
        for (za::SizeT i = message.find('"') + 1; i < message.size(); ++i)
        {
            if (message[i] == '"' && (++i == message.size() || message[i] != '"'))
                break;

            directory += message[i];
        }

        m_directory = directory;
    }
}


////////////////////////////////////////////////////////////
Ftp::DirectoryResponse::DirectoryResponse()  = default;
Ftp::DirectoryResponse::~DirectoryResponse() = default;


////////////////////////////////////////////////////////////
Ftp::DirectoryResponse::DirectoryResponse(const DirectoryResponse&)                 = default;
Ftp::DirectoryResponse& Ftp::DirectoryResponse::operator=(const DirectoryResponse&) = default;


////////////////////////////////////////////////////////////
Ftp::DirectoryResponse::DirectoryResponse(DirectoryResponse&&) noexcept                 = default;
Ftp::DirectoryResponse& Ftp::DirectoryResponse::operator=(DirectoryResponse&&) noexcept = default;


////////////////////////////////////////////////////////////
const Path& Ftp::DirectoryResponse::getDirectory() const
{
    return m_directory;
}


////////////////////////////////////////////////////////////
struct Ftp::ListingResponse::Impl
{
    za::Vector<za::String> listing; //!< Directory/file names extracted from the data
};


////////////////////////////////////////////////////////////
Ftp::ListingResponse::ListingResponse(const Ftp::Response& response, za::StringView data) : Ftp::Response(response)
{
    if (isOk())
    {
        // Fill the array of strings
        za::SizeT lastPos = 0;
        for (za::SizeT pos = data.find("\r\n"); pos != za::String::nPos; pos = data.find("\r\n", lastPos))
        {
            m_impl->listing.pushBack(data.substrByPosLen(lastPos, pos - lastPos).to<za::String>());
            lastPos = pos + 2;
        }
    }
}


////////////////////////////////////////////////////////////
Ftp::ListingResponse::~ListingResponse() = default;


////////////////////////////////////////////////////////////
Ftp::ListingResponse::ListingResponse(const ListingResponse&)                 = default;
Ftp::ListingResponse& Ftp::ListingResponse::operator=(const ListingResponse&) = default;


////////////////////////////////////////////////////////////
Ftp::ListingResponse::ListingResponse(ListingResponse&&) noexcept                 = default;
Ftp::ListingResponse& Ftp::ListingResponse::operator=(ListingResponse&&) noexcept = default;


////////////////////////////////////////////////////////////
za::Span<const za::String> Ftp::ListingResponse::getListing() const
{
    return {m_impl->listing.data(), m_impl->listing.size()};
}


////////////////////////////////////////////////////////////
struct Ftp::Impl
{
    ////////////////////////////////////////////////////////////
    /// \brief Receive the next line of the control connection, without its line ending
    ///
    /// \return `false` if the connection was closed
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] bool receiveLine(za::String& line)
    {
        // A line can arrive in several pieces, and one piece can contain several lines
        za::SizeT lineEnd     = 0;
        za::SizeT searchStart = 0;
        while ((lineEnd = receiveBuffer.find('\n', searchStart)) == za::String::nPos)
        {
            searchStart = receiveBuffer.size();

            char      buffer[1024];
            za::SizeT length = 0;

            if (!commandSocket.hasValue() || commandSocket->receive(buffer, sizeof(buffer), length) != Socket::Status::Done)
                return false;

            receiveBuffer.append(buffer, length);
        }

        line = receiveBuffer.substrByPosLen(0u, lineEnd);
        receiveBuffer.erase(0u, lineEnd + 1u);

        if (!line.empty() && line.back() == '\r')
            line.erase(line.size() - 1);

        return true;
    }

    za::Optional<TcpSocket> commandSocket; //!< Socket holding the control connection with the server
    za::String              receiveBuffer; //!< Received command data that is yet to be processed
};


////////////////////////////////////////////////////////////
Ftp::Ftp() = default;


////////////////////////////////////////////////////////////
Ftp::~Ftp()
{
    (void)disconnect();
}


////////////////////////////////////////////////////////////
Ftp::Response Ftp::connect(IpAddress server, unsigned short port, Time timeout)
{
    Response response(Response::Status::ConnectionFailed); // Use a single local variable for NRVO

    m_impl->receiveBuffer.clear();
    m_impl->commandSocket = TcpSocket::create(/* isBlocking */ true);
    if (!m_impl->commandSocket.hasValue())
        return response;

    if (m_impl->commandSocket->connect(server, port, timeout) != Socket::Status::Done)
    {
        m_impl->commandSocket.reset();
        return response;
    }

    // Get the response to the connection: a server that is not ready yet announces that first, and greets later
    do
        response = getResponse();
    while (response.getStatus() == Response::Status::ServiceReadySoon);

    return response;
}


////////////////////////////////////////////////////////////
Ftp::Response Ftp::login()
{
    return login("anonymous", "user@zancle.org");
}


////////////////////////////////////////////////////////////
Ftp::Response Ftp::login(za::StringView name, za::StringView password)
{
    if (!canBeSent(password))
        return Response(Response::Status::ParametersUnknown);

    Response response = sendCommand("USER", name);

    // A server that needs no password logs the user in at once, and can reject one that it did not ask for
    if (response.isOk() && response.getStatus() != Response::Status::LoggedIn)
        response = sendCommand("PASS", password);

    return response;
}


////////////////////////////////////////////////////////////
Ftp::Response Ftp::disconnect()
{
    Response response; // Use a single local variable for NRVO

    if (!m_impl->commandSocket.hasValue())
    {
        response = Response(Response::Status::ConnectionClosed);
        return response;
    }

    // Send the exit command
    response = sendCommand("QUIT");

    // Tear down the control connection unconditionally, even if QUIT failed
    // or the server never replied: otherwise the socket would linger until
    // the Ftp object is destroyed.
    m_impl->commandSocket.reset();
    m_impl->receiveBuffer.clear();

    return response;
}


////////////////////////////////////////////////////////////
Ftp::Response Ftp::keepAlive()
{
    return sendCommand("NOOP");
}


////////////////////////////////////////////////////////////
Ftp::DirectoryResponse Ftp::getWorkingDirectory()
{
    return {sendCommand("PWD")};
}


////////////////////////////////////////////////////////////
Ftp::ListingResponse Ftp::getDirectoryListing(za::StringView directory)
{
    if (!canBeSent(directory))
        return {Response(Response::Status::ParametersUnknown), {}};

    // Open a data channel on default port (20) using ASCII transfer mode
    za::String  listing;
    DataChannel data(*this);
    Response    response = data.open(TransferMode::Ascii);
    if (response.isOk())
    {
        // Tell the server to send us the listing
        response = sendCommand("NLST", directory);
        if (response.isOk())
        {
            // Receive the listing
            const bool isComplete = data.receive(listing);

            // Get the response from the server
            response = getResponse();

            if (response.isOk() && !isComplete)
                response = Response(Response::Status::ConnectionClosed);
        }
    }

    return {response, ZA_MOVE(listing)};
}


////////////////////////////////////////////////////////////
Ftp::Response Ftp::changeDirectory(za::StringView directory)
{
    return sendCommand("CWD", directory);
}


////////////////////////////////////////////////////////////
Ftp::Response Ftp::parentDirectory()
{
    return sendCommand("CDUP");
}


////////////////////////////////////////////////////////////
Ftp::Response Ftp::createDirectory(za::StringView name)
{
    return sendCommand("MKD", name);
}


////////////////////////////////////////////////////////////
Ftp::Response Ftp::deleteDirectory(za::StringView name)
{
    return sendCommand("RMD", name);
}


////////////////////////////////////////////////////////////
Ftp::Response Ftp::renameFile(const Path& file, const Path& newName)
{
    const auto remoteNewName = toRemotePath(newName);
    if (!canBeSent(remoteNewName))
        return Response(Response::Status::ParametersUnknown);

    Response response = sendCommand("RNFR", toRemotePath(file));
    if (response.isOk())
        response = sendCommand("RNTO", remoteNewName);

    return response;
}


////////////////////////////////////////////////////////////
Ftp::Response Ftp::deleteFile(const Path& name)
{
    return sendCommand("DELE", toRemotePath(name));
}


////////////////////////////////////////////////////////////
Ftp::Response Ftp::download(const Path& remoteFile, const Path& localPath, TransferMode mode)
{
    Response response; // Use a single local variable for NRVO

    const auto remotePath = toRemotePath(remoteFile);
    if (!canBeSent(remotePath))
    {
        response = Response(Response::Status::ParametersUnknown);
        return response;
    }

    // Open a data channel using the given transfer mode
    DataChannel data(*this);
    response = data.open(mode);

    if (!response.isOk())
        return response;

    // Tell the server to start the transfer
    response = sendCommand("RETR", remotePath);

    if (!response.isOk())
        return response;

    // Create the file and truncate it if necessary
    const Path filepath = localPath / remoteFile.getFilename();

    auto optFile = OutFile::open(filepath, FileOpenMode::bin | FileOpenMode::trunc);
    if (!optFile.hasValue())
    {
        // Abort the transfer. The server still sends its final response, which must not be taken for the one of the next command.
        data.close();
        (void)getResponse();

        response = Response(Response::Status::InvalidFile);
        return response;
    }

    // Receive the file data. The file must be closed before it can be deleted below.
    const bool isReceived = data.receive(*optFile);
    const bool isWritten  = optFile->close();

    // Get the response from the server
    response = getResponse();

    if (response.isOk() && !(isReceived && isWritten))
        response = Response(Response::Status::InvalidFile);

    // If the download was unsuccessful, delete the partial file
    if (!response.isOk())
        if (!filepath.removeFromDisk())
            priv::errMsg("Failed to delete '{}'", filepath);

    return response;
}


////////////////////////////////////////////////////////////
Ftp::Response Ftp::upload(const Path& localFile, const Path& remotePath, TransferMode mode, bool append)
{
    Response response; // Use a single local variable for NRVO

    const auto remoteFile = toRemotePath(remotePath / localFile.getFilename());
    if (!canBeSent(remoteFile))
    {
        response = Response(Response::Status::ParametersUnknown);
        return response;
    }

    // Get the contents of the file to send
    auto optFile = InFile::open(localFile, FileOpenMode::bin);
    if (!optFile.hasValue())
    {
        response = Response(Response::Status::InvalidFile);
        return response;
    }
    auto& file = *optFile;

    // Open a data channel using the given transfer mode
    DataChannel data(*this);
    response = data.open(mode);

    if (!response.isOk())
        return response;

    // Tell the server to start the transfer
    response = sendCommand(append ? "APPE" : "STOR", remoteFile);

    if (!response.isOk())
        return response;

    // Send the file data
    const bool isSent = data.send(file);

    // Get the response from the server
    response = getResponse();

    // The server cannot know that something is missing
    if (response.isOk() && !isSent)
        response = Response(Response::Status::InvalidFile);

    return response;
}


////////////////////////////////////////////////////////////
Ftp::Response Ftp::sendCommand(za::StringView command, za::StringView parameter)
{
    if (!canBeSent(command) || !canBeSent(parameter))
        return Response(Response::Status::ParametersUnknown);

    // Build the command string
    auto commandStr = command.to<za::String>();

    if (parameter.empty())
        commandStr += "\r\n";
    else
    {
        // TODO P2: concat utility from Open Hexagon?
        commandStr += ' ';
        commandStr += parameter.to<za::String>();
        commandStr += "\r\n";
    }

    if (!m_impl->commandSocket.hasValue())
        return Response(Response::Status::ConnectionClosed);

    // Send it to the server
    if (m_impl->commandSocket->send(commandStr.cStr(), commandStr.size()) != Socket::Status::Done)
        return Response(Response::Status::ConnectionClosed);

    // Get the response
    return getResponse();
}


////////////////////////////////////////////////////////////
Ftp::Response Ftp::getResponse()
{
    // The last line of a multi-line response starts with the same code as the first one, followed by a space
    unsigned int multilineCode = 0;
    za::String   message;
    za::String   line;

    while (m_impl->receiveLine(line))
    {
        // Leading whitespace is not a part of the message
        za::ScnStringSource scanner{line};
        za::scnSkipWhitespace(scanner);

        const bool           isIndented = scanner.bytesConsumed() != 0u;
        const za::StringView text       = scanner.remaining();

        if (text.empty())
            continue;

        unsigned int code      = 0;
        const bool   hasCode   = za::scnInto(scanner, code);
        const char   separator = scanner.peek().valueOr(' '); // The text after the code is optional

        if (multilineCode == 0)
        {
            if (!hasCode)
                return Response(Response::Status::InvalidResponse);

            message = scanner.remaining();

            if (separator != '-')
                return Response(static_cast<Response::Status>(code), message);

            multilineCode = code;
        }
        else
        {
            message += text;

            if (hasCode && code == multilineCode && !isIndented && separator == ' ')
                return Response(static_cast<Response::Status>(code), message);
        }

        message += '\n';
    }

    return Response(Response::Status::ConnectionClosed);
}


////////////////////////////////////////////////////////////
Ftp::DataChannel::DataChannel(Ftp& owner) : m_ftp(owner)
{
}


////////////////////////////////////////////////////////////
Ftp::Response Ftp::DataChannel::open(Ftp::TransferMode mode)
{
    // Open a data connection in passive mode (we connect to the server)
    Ftp::Response response = m_ftp.sendCommand("PASV"); // Use a single local variable for NRVO

    if (!response.isOk())
        return response;

    // Extract the connection address and port from the response: six numbers, separated by one character
    const za::StringView message = response.getMessage();
    const za::SizeT      begin   = message.findFirstOf("0123456789");

    za::ScnStringSource scanner{begin == za::StringView::nPos ? za::StringView{} : message.substrByPosLen(begin)};
    unsigned int        data[6]{};

    for (unsigned int& datum : data)
    {
        if (&datum != data && scanner.peek())
            scanner.consume();

        if (!za::scnInto(scanner, datum) || datum > 255u)
        {
            response = Ftp::Response(Ftp::Response::Status::InvalidResponse);
            return response;
        }
    }

    // Reconstruct connection port and address
    const auto      port = static_cast<za::U16>(data[4] * 256u + data[5]);
    const IpAddress address(static_cast<za::U8>(data[0]),
                            static_cast<za::U8>(data[1]),
                            static_cast<za::U8>(data[2]),
                            static_cast<za::U8>(data[3]));

    // Create and connect the data channel socket
    m_dataSocket = TcpSocket::create(/* isBlocking */ true);
    if (!m_dataSocket.hasValue())
    {
        response = Ftp::Response(Ftp::Response::Status::ConnectionFailed);
        return response;
    }

    if (m_dataSocket->connect(address, port) != Socket::Status::Done)
    {
        m_dataSocket.reset();

        response = Ftp::Response(Ftp::Response::Status::ConnectionFailed);
        return response;
    }

    // Translate the transfer mode to the corresponding FTP parameter
    za::String modeStr;
    switch (mode)
    {
        case Ftp::TransferMode::Binary:
            modeStr = "I";
            break;
        case Ftp::TransferMode::Ascii:
            modeStr = "A";
            break;
        case Ftp::TransferMode::Ebcdic:
            modeStr = "E";
            break;
    }

    // Set the transfer mode
    response = m_ftp.sendCommand("TYPE", modeStr);
    return response;
}


////////////////////////////////////////////////////////////
bool Ftp::DataChannel::receive(auto& stream)
{
    ZA_ASSERT(m_dataSocket.hasValue() && "DataChannel::receive called without open()");

    // For sinks that report errors (`OutFile`), `write` returns `[[nodiscard]] bool`
    // and we propagate. For pure-memory sinks (`za::String`), `write` isn't
    // available -- fall back to `append`, which always succeeds.
    const auto sinkAccepts = [&stream](const char* data, za::SizeT n) -> bool
    {
        if constexpr (requires { stream.write(data, n); })
            return stream.write(data, n);
        else
        {
            stream.append(data, n);
            return true;
        }
    };

    // Receive data
    char           buffer[16'384];
    za::SizeT      received = 0;
    Socket::Status status{};
    while ((status = m_dataSocket->receive(buffer, sizeof(buffer), received)) == Socket::Status::Done)
    {
        if (!sinkAccepts(buffer, received))
        {
            priv::errMsg("FTP Error: Writing to the file has failed");
            break;
        }
    }

    close();

    // The server closes the connection at the end of the data
    return status == Socket::Status::Disconnected;
}


////////////////////////////////////////////////////////////
bool Ftp::DataChannel::send(auto& stream)
{
    ZA_ASSERT(m_dataSocket.hasValue() && "DataChannel::send called without open()");

    // Send data
    char buffer[16'384];
    bool isComplete = false;

    for (;;)
    {
        za::SizeT count = 0;
        if (!stream.read(buffer, sizeof(buffer), count))
        {
            priv::errMsg("FTP Error: Reading from the file has failed");
            break;
        }

        if (count == 0u) // EOF
        {
            isComplete = true;
            break;
        }

        if (m_dataSocket->send(buffer, count) != Socket::Status::Done)
            break;
    }

    close();
    return isComplete;
}


////////////////////////////////////////////////////////////
void Ftp::DataChannel::close()
{
    m_dataSocket.reset();
}

} // namespace za
