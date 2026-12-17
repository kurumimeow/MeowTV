#pragma once
#include "HttpClient.hpp"
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_set>

namespace MeowTV
{
    class HttpSession
    {
    public:
        HttpResponse Send(HttpRequest request);

        void SetHeader(std::string name, std::string value);
        void RemoveHeader(std::string_view name);

        void SetCookie(std::string name, std::string value);
        void RemoveCookie(std::string_view name);

        HttpHeaders Headers() const;
        HttpCookies Cookies() const;

        void SetHeaders(HttpHeaders headers);
        void SetCookies(HttpCookies cookies);

        // Cookies in this set are returned to the caller but are not
        // persisted into the session's default cookie collection.
        void IgnoreResponseCookie(std::string name);

    private:
        HttpClient m_Client;
        mutable std::mutex m_Mutex;
        HttpHeaders m_DefaultHeaders;
        HttpCookies m_DefaultCookies;
        std::unordered_set<std::string> m_IgnoredResponseCookies;
    };
}