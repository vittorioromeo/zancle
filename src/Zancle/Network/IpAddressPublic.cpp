// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Network/Http.hpp"
#include "Zancle/Network/IpAddress.hpp"
#include "Zancle/Network/IpAddressUtils.hpp"

#include "Zancle/Err/Err.hpp"

#include "Zancle/String/String.hpp"

#include "Zancle/Chrono/Time.hpp"

#include "Zancle/Vocabulary/Optional.hpp"


// This function has its own file, because it needs `Http` and Mbed TLS: programs that do not use it should not link them
namespace za
{
////////////////////////////////////////////////////////////
za::Optional<IpAddress> IpAddress::getPublicAddress(Time timeout)
{
    // The trick here is more complicated, because the only way
    // to get our public IP address is to get it from a distant computer.
    // Here we get the web page from http://vittorioromeo.com/ip.php
    // and parse the result to extract our IP address
    // (not very hard: the web page contains only our IP address).
    Http server("vittorioromeo.com");

    const Http::Request  request("/ip.php", Http::Request::Method::Get);
    const Http::Response page = server.sendRequest(request, timeout);

    const Http::Response::Status status = page.getStatus();

    if (status == Http::Response::Status::Ok)
        return IpAddressUtils::resolve(page.getBody());

    priv::errMsg("Failed to retrieve public address from external IP resolution server (HTTP response status {})",
                 static_cast<int>(status));

    return za::nullOpt;
}

} // namespace za
