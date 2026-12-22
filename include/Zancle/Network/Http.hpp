#pragma once
// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Network/Export.hpp"

#include "Zancle/Chrono/Time.hpp"

#include "Zancle/Vocabulary/InPlacePImpl.hpp"


////////////////////////////////////////////////////////////
// Forward declarations
////////////////////////////////////////////////////////////
namespace za
{
class String;
} // namespace za


namespace za
{
////////////////////////////////////////////////////////////
/// \brief A HTTP client
///
////////////////////////////////////////////////////////////
class ZA_NETWORK_API Http
{
public:
    ////////////////////////////////////////////////////////////
    /// \brief HTTP request
    ///
    ////////////////////////////////////////////////////////////
    class ZA_NETWORK_API Request
    {
    public:
        ////////////////////////////////////////////////////////////
        /// \brief Enumerate the available HTTP methods for a request
        ///
        ////////////////////////////////////////////////////////////
        enum class Method : unsigned char
        {
            Get,   //!< Request in get mode, standard method to retrieve a page
            Post,  //!< Request in post mode, usually to send data to a page
            Head,  //!< Request a page's header only
            Put,   //!< Request in put mode, useful for a REST API
            Delete //!< Request in delete mode, useful for a REST API
        };

        ////////////////////////////////////////////////////////////
        /// \brief Default constructor
        ///
        /// This constructor creates a GET request, with the root
        /// URI ("/") and an empty body.
        ///
        /// \param uri    Target URI
        /// \param method Method to use for the request
        /// \param body   Content of the request's body
        ///
        ////////////////////////////////////////////////////////////
        [[nodiscard]] Request(const za::String& uri, Method method, const za::String& body);
        [[nodiscard]] Request(const za::String& uri, Method method);
        [[nodiscard]] Request(const za::String& uri);
        [[nodiscard]] Request();

        ////////////////////////////////////////////////////////////
        /// \brief Destructor
        ///
        ////////////////////////////////////////////////////////////
        ~Request();

        ////////////////////////////////////////////////////////////
        /// \brief Copy constructor
        ///
        ////////////////////////////////////////////////////////////
        Request(const Request&);

        ////////////////////////////////////////////////////////////
        /// \brief Copy assignment
        ///
        ////////////////////////////////////////////////////////////
        Request& operator=(const Request&);

        ////////////////////////////////////////////////////////////
        /// \brief Move constructor
        ///
        ////////////////////////////////////////////////////////////
        Request(Request&&) noexcept;

        ////////////////////////////////////////////////////////////
        /// \brief Move assignment
        ///
        ////////////////////////////////////////////////////////////
        Request& operator=(Request&&) noexcept;

        ////////////////////////////////////////////////////////////
        /// \brief Set the value of a field
        ///
        /// The field is created if it doesn't exist. The name of
        /// the field is case-insensitive.
        /// By default, a request doesn't contain any field (but the
        /// mandatory fields are added later by the HTTP client when
        /// sending the request).
        ///
        /// \param field Name of the field to set
        /// \param value Value of the field
        ///
        ////////////////////////////////////////////////////////////
        void setField(const za::String& field, const za::String& value);

        ////////////////////////////////////////////////////////////
        /// \brief Set the request method
        ///
        /// See the Method enumeration for a complete list of all
        /// the available methods.
        /// The method is `Http::Request::Method::Get` by default.
        ///
        /// \param method Method to use for the request
        ///
        ////////////////////////////////////////////////////////////
        void setMethod(Method method);

        ////////////////////////////////////////////////////////////
        /// \brief Set the requested URI
        ///
        /// The URI is the resource (usually a web page or a file)
        /// that you want to get or post.
        /// The URI is "/" (the root page) by default.
        ///
        /// \param uri URI to request, relative to the host
        ///
        ////////////////////////////////////////////////////////////
        void setUri(const za::String& uri);

        ////////////////////////////////////////////////////////////
        /// \brief Set the HTTP version for the request
        ///
        /// The HTTP version is 1.0 by default.
        ///
        /// \param major Major HTTP version number
        /// \param minor Minor HTTP version number
        ///
        ////////////////////////////////////////////////////////////
        void setHttpVersion(unsigned int major, unsigned int minor);

        ////////////////////////////////////////////////////////////
        /// \brief Set the body of the request
        ///
        /// The body of a request is optional and mostly makes sense
        /// for POST and PUT requests. It is sent with any method.
        /// The body is empty by default.
        ///
        /// \param body Content of the body
        ///
        ////////////////////////////////////////////////////////////
        void setBody(const za::String& body);

    private:
        friend class Http;

        ////////////////////////////////////////////////////////////
        /// \brief Check if the request defines a field
        ///
        /// This function uses case-insensitive comparisons.
        ///
        /// \param field Name of the field to test
        ///
        /// \return `true` if the field exists, `false` otherwise
        ///
        ////////////////////////////////////////////////////////////
        [[nodiscard]] bool hasField(const za::String& field) const;

        ////////////////////////////////////////////////////////////
        // Member data
        ////////////////////////////////////////////////////////////
        struct Impl;
        za::InPlacePImpl<Impl, 192> m_impl; //!< Implementation details
    };

    ////////////////////////////////////////////////////////////
    /// \brief HTTP response
    ///
    ////////////////////////////////////////////////////////////
    class ZA_NETWORK_API Response
    {
    public:
        ////////////////////////////////////////////////////////////
        /// \brief Enumerate all the valid status codes for a response
        ///
        ////////////////////////////////////////////////////////////
        enum class Status
        {
            // 2xx: success
            Ok        = 200, //!< Most common code returned when operation was successful
            Created   = 201, //!< The resource has successfully been created
            Accepted  = 202, //!< The request has been accepted, but will be processed later by the server
            NoContent = 204, //!< The server didn't send any data in return
            ResetContent = 205, //!< The server informs the client that it should clear the view (form) that caused the request to be sent
            PartialContent = 206, //!< The server has sent a part of the resource, as a response to a partial GET request

            // 3xx: redirection
            MultipleChoices  = 300, //!< The requested page can be accessed from several locations
            MovedPermanently = 301, //!< The requested page has permanently moved to a new location
            MovedTemporarily = 302, //!< The requested page has temporarily moved to a new location
            NotModified = 304, //!< For conditional requests, means the requested page hasn't changed and doesn't need to be refreshed

            // 4xx: client error
            BadRequest   = 400,        //!< The server couldn't understand the request (syntax error)
            Unauthorized = 401,        //!< The requested page needs an authentication to be accessed
            Forbidden    = 403,        //!< The requested page cannot be accessed at all, even with authentication
            NotFound     = 404,        //!< The requested page doesn't exist
            RangeNotSatisfiable = 416, //!< The server can't satisfy the partial GET request (with a "Range" header field)

            // 5xx: server error
            InternalServerError = 500, //!< The server encountered an unexpected error
            NotImplemented      = 501, //!< The server doesn't implement a requested feature
            BadGateway          = 502, //!< The gateway server has received an error from the source server
            ServiceNotAvailable = 503, //!< The server is temporarily unavailable (overloaded, in maintenance, etc...)
            GatewayTimeout      = 504, //!< The gateway server couldn't receive a response from the source server
            VersionNotSupported = 505, //!< The server doesn't support the requested HTTP version

            // 10xx: Zancle custom codes
            InvalidResponse  = 1000, //!< Response is not a valid HTTP one
            ConnectionFailed = 1001  //!< Connection with server failed
        };

        ////////////////////////////////////////////////////////////
        /// \brief Default constructor
        ///
        ////////////////////////////////////////////////////////////
        [[nodiscard]] Response();

        ////////////////////////////////////////////////////////////
        /// \brief Destructor
        ///
        ////////////////////////////////////////////////////////////
        ~Response();

        ////////////////////////////////////////////////////////////
        /// \brief Copy constructor
        ///
        ////////////////////////////////////////////////////////////
        Response(const Response&);

        ////////////////////////////////////////////////////////////
        /// \brief Copy assignment
        ///
        ////////////////////////////////////////////////////////////
        Response& operator=(const Response&);

        ////////////////////////////////////////////////////////////
        /// \brief Move constructor
        ///
        ////////////////////////////////////////////////////////////
        Response(Response&&) noexcept;

        ////////////////////////////////////////////////////////////
        /// \brief Move assignment
        ///
        ////////////////////////////////////////////////////////////
        Response& operator=(Response&&) noexcept;

        ////////////////////////////////////////////////////////////
        /// \brief Get the value of a field
        ///
        /// If the field `field` is not found in the response header,
        /// the empty string is returned. This function uses
        /// case-insensitive comparisons.
        ///
        /// \param field Name of the field to get
        ///
        /// \return Value of the field, or empty string if not found
        ///
        ////////////////////////////////////////////////////////////
        [[nodiscard]] const za::String& getField(const za::String& field) const;

        ////////////////////////////////////////////////////////////
        /// \brief Get the response status code
        ///
        /// The status code should be the first thing to be checked
        /// after receiving a response, it defines whether it is a
        /// success, a failure or anything else (see the Status
        /// enumeration).
        ///
        /// \return Status code of the response
        ///
        ////////////////////////////////////////////////////////////
        [[nodiscard]] Status getStatus() const;

        ////////////////////////////////////////////////////////////
        /// \brief Get the major HTTP version number of the response
        ///
        /// \return Major HTTP version number
        ///
        /// \see `getMinorHttpVersion`
        ///
        ////////////////////////////////////////////////////////////
        [[nodiscard]] unsigned int getMajorHttpVersion() const;

        ////////////////////////////////////////////////////////////
        /// \brief Get the minor HTTP version number of the response
        ///
        /// \return Minor HTTP version number
        ///
        /// \see `getMajorHttpVersion`
        ///
        ////////////////////////////////////////////////////////////
        [[nodiscard]] unsigned int getMinorHttpVersion() const;

        ////////////////////////////////////////////////////////////
        /// \brief Get the body of the response
        ///
        /// The body of a response may contain:
        /// \li the requested page (for GET requests)
        /// \li a response from the server (for POST requests)
        /// \li nothing (for HEAD requests)
        /// \li an error message (in case of an error)
        ///
        /// \return The response body
        ///
        ////////////////////////////////////////////////////////////
        [[nodiscard]] const za::String& getBody() const;

    private:
        friend class Http;

        ////////////////////////////////////////////////////////////
        /// \brief Construct the header from a response string
        ///
        /// This function is used by `Http` to build the response
        /// of a request.
        ///
        /// \param data Content of the response to parse
        ///
        ////////////////////////////////////////////////////////////
        void parse(const za::String& data);

        ////////////////////////////////////////////////////////////
        // Member data
        ////////////////////////////////////////////////////////////
        struct Impl;
        za::InPlacePImpl<Impl, 128> m_impl; //!< Implementation details
    };

    ////////////////////////////////////////////////////////////
    /// \brief Default constructor
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] Http();

    ////////////////////////////////////////////////////////////
    /// \brief Destructor
    ///
    ////////////////////////////////////////////////////////////
    ~Http();

    ////////////////////////////////////////////////////////////
    /// \brief Construct the HTTP client with the target host
    ///
    /// This is equivalent to calling `setHost(host, port)`.
    /// The port has a default value of 0, which means that the
    /// HTTP client will use the right port according to the
    /// protocol used (80 for HTTP). You should leave it like
    /// this unless you really need a port other than the
    /// standard one, or use an unknown protocol.
    ///
    /// \param host Web server to connect to
    /// \param port Port to use for connection
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] Http(const za::String& host, unsigned short port = 0);

    ////////////////////////////////////////////////////////////
    /// \brief Deleted copy constructor
    ///
    ////////////////////////////////////////////////////////////
    Http(const Http&) = delete;

    ////////////////////////////////////////////////////////////
    /// \brief Deleted copy assignment
    ///
    ////////////////////////////////////////////////////////////
    Http& operator=(const Http&) = delete;

    ////////////////////////////////////////////////////////////
    /// \brief Set the target host
    ///
    /// This function just stores the host address and port, it
    /// doesn't actually connect to it until you send a request.
    /// It does however try to resolve the address.
    /// The port has a default value of 0, which means that the
    /// HTTP client will use the right port according to the
    /// protocol used (80 for HTTP). You should leave it like
    /// this unless you really need a port other than the
    /// standard one, or use an unknown protocol.
    ///
    /// \param host Web server to connect to
    /// \param port Port to use for connection
    ///
    /// \return `true` if the host has been resolved and is valid, `false` otherwise
    ///
    ////////////////////////////////////////////////////////////
    bool setHost(const za::String& host, unsigned short port = 0);

    ////////////////////////////////////////////////////////////
    /// \brief Send a HTTP request and return the server's response.
    ///
    /// You must have a valid host before sending a request (see `setHost`).
    /// Any missing mandatory header field in the request will be added
    /// with an appropriate value.
    /// Warning: this function waits for the server's response and may
    /// not return instantly; use a thread if you don't want to block your
    /// application, or use a timeout to limit the time to wait. A value
    /// of `Time{}` means that the client will use the system default timeout
    /// (which is usually pretty long).
    ///
    /// Nothing is sent if the URI, or the name or the value of a field,
    /// contains a line break, as it could add fields of its own. The
    /// status of the response is then `Response::Status::BadRequest`.
    ///
    /// \param request      Request to send
    /// \param timeout      Maximum time to wait
    /// \param verifyServer Verify the server if using HTTPS
    ///
    /// \return Server's response
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] Response sendRequest(const Request& request, Time timeout = {}, bool verifyServer = true);

private:
    ////////////////////////////////////////////////////////////
    // Member data
    ////////////////////////////////////////////////////////////
    struct Impl;
    za::InPlacePImpl<Impl, 256> m_impl; //!< Implementation details
};

} // namespace za


////////////////////////////////////////////////////////////
/// \class za::Http
/// \ingroup network
///
/// `za::Http` is a very simple HTTP client that allows you
/// to communicate with a web server. You can retrieve
/// web pages, send data to an interactive resource,
/// download a remote file, etc. The HTTPS protocol is
/// supported using TLS connections only.
///
/// The HTTP client is split into 3 classes:
/// \li `za::Http::Request`
/// \li `za::Http::Response`
/// \li `za::Http`
///
/// `za::Http::Request` builds the request that will be
/// sent to the server. A request is made of:
/// \li a method (what you want to do)
/// \li a target URI (usually the name of the web page or file)
/// \li one or more header fields (options that you can pass to the server)
/// \li an optional body (mostly for POST and PUT requests)
///
/// `za::Http::Response` parse the response from the web server
/// and provides getters to read them. The response contains:
/// \li a status code
/// \li header fields (that may be answers to the ones that you requested)
/// \li a body, which contains the contents of the requested resource
///
/// `za::Http` provides a simple function, SendRequest, to send a
/// `za::Http::Request` and return the corresponding `za::Http::Response`
/// from the server.
///
/// Usage example:
/// \code
/// // Create a new HTTP client
/// za::Http http;
///
/// // We'll work on https://www.zancle.org
/// if (!http.setHost("https://www.zancle.org"))
///     return;
///
/// // Prepare a request to get the '/learn/' page
/// za::Http::Request request("/learn/");
///
/// // Send the request
/// za::Http::Response response = http.sendRequest(request);
///
/// // Check the status code and display the result
/// za::Http::Response::Status status = response.getStatus();
/// if (status == za::Http::Response::Status::Ok)
/// {
///     za::printLn("{}", response.getBody());
/// }
/// else
/// {
///     za::printLn("Error {}", static_cast<int>(status));
/// }
/// \endcode
///
////////////////////////////////////////////////////////////
