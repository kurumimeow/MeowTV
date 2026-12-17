#pragma once
#include <curl/curl.h>
#include <string_view>

namespace MeowTV
{
    class CurlHeaders;

    class CurlSession
    {
    public:
        CurlSession();
        ~CurlSession();

        CurlSession(const CurlSession&) = delete;
        CurlSession& operator=(const CurlSession&) = delete;

        CurlSession(CurlSession&&) noexcept;
        CurlSession& operator=(CurlSession&&) noexcept;

        bool Valid() const;
        CURL* Get() const;
        void Reset();
        void SetHeaders(const CurlHeaders& headers);
        void SetCookies(std::string_view cookies);

    private:
        CURL* m_Handle{};
    };
}