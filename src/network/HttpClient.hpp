#pragma once
#include "HttpRequest.hpp"
#include "HttpResponse.hpp"
#include "CurlSession.hpp"
#include <mutex>
#include <unordered_map>
#include <string>
#include <optional>
#include <vector>

namespace MeowTV
{
    class HttpClient
    {
    public:
        HttpResponse Send(const HttpRequest& request) const;

    private:
        struct UrlTarget
        {
            std::string Host;
            std::string Port;
        };

        HttpResponse SendOnce(const HttpRequest& request, std::string_view resolveEntry, long connectTimeoutMs) const;

        static std::optional<UrlTarget> ParseUrlTarget(std::string_view url);
        static std::vector<std::string> ResolveIpv4Addresses(std::string_view hostname);

        std::vector<std::string> GetIpv4Addresses(const std::string& hostname, bool refresh) const;

        static std::string BuildUrl(CURL* handle, const HttpRequest& request);
        static std::string BuildQuery(CURL* handle, const HttpParameters& parameters);
        static std::string Escape(CURL* handle, std::string_view value);
        static std::string BuildCookieHeader(const HttpCookies& cookies);
        static void ParseCookie(std::string_view value, HttpCookies& cookies);

        static size_t WriteCallback(void* contents, size_t size, size_t nmemb, void* userdata);
        static size_t HeaderCallback(char* buffer, size_t size, size_t nitems, void* userdata);

    private:
        mutable std::mutex m_DnsMutex;
        mutable std::unordered_map<std::string, std::vector<std::string>> m_Ipv4Cache;
    };
}