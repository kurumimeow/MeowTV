#pragma once
#include "HttpMethod.hpp"
#include "HttpHeaders.hpp"
#include "HttpParameters.hpp"
#include "HttpCookies.hpp"
#include <string>
#include <atomic>

namespace MeowTV
{
    class HttpRequest
    {
    public:
        HttpMethod Method = HttpMethod::Get;
        std::string Url;
        std::string Body;
        HttpHeaders Headers;
        HttpParameters Parameters;
        HttpCookies Cookies;

        long Timeout = 60L;
        long ConnectTimeout = 15L;

        long LowSpeedLimit = 0L;
        long LowSpeedTime = 0L;

        bool ForceIpv4 = false;
        bool RetryIpv4Addresses = false;
        long AddressConnectTimeoutMs = 5000L;

        // Keep sensitive API headers out of libcurl verbose output when needed.
        bool Verbose = true;

        // Optional request-local cancellation. This is combined with the
        // existing background-task cancellation by HttpClient.
        const std::atomic_bool* CancellationFlag = nullptr;
    };
}