#pragma once
#include "HttpHeaders.hpp"
#include "HttpCookies.hpp"
#include <string>

namespace MeowTV
{
    class HttpResponse
    {
    public:
        long StatusCode{};

        int TransportCode{};
        std::string TransportError;
        std::string EffectiveUrl;

        double NameLookupTime{};
        double ConnectTime{};
        double StartTransferTime{};
        double TotalTime{};

        std::string Body;
        HttpHeaders Headers;
        HttpCookies Cookies;

        bool Success() const
        {
            return TransportCode == 0 && StatusCode >= 200 && StatusCode < 300;
        }
    };
}