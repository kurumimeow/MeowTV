#include "CurlSession.hpp"
#include "CurlHeaders.hpp"

namespace MeowTV
{
    CurlSession::CurlSession()
    {
        m_Handle = curl_easy_init();
    }

    CurlSession::~CurlSession()
    {
        if (m_Handle)
            curl_easy_cleanup(m_Handle);
    }

    CurlSession::CurlSession(CurlSession&& other) noexcept
    {
        m_Handle = other.m_Handle;
        other.m_Handle = nullptr;
    }

    CurlSession& CurlSession::operator=(CurlSession&& other) noexcept
    {
        if (this == &other)
            return *this;

        if (m_Handle)
            curl_easy_cleanup(m_Handle);

        m_Handle = other.m_Handle;
        other.m_Handle = nullptr;

        return *this;
    }

    bool CurlSession::Valid() const
    {
        return m_Handle != nullptr;
    }

    CURL* CurlSession::Get() const
    {
        return m_Handle;
    }

    void CurlSession::Reset()
    {
        if (m_Handle)
            curl_easy_reset(m_Handle);
    }

    void CurlSession::SetHeaders(const CurlHeaders& headers)
    {
        curl_easy_setopt(m_Handle, CURLOPT_HTTPHEADER, headers.Get());
    }

    void CurlSession::SetCookies(std::string_view cookies)
    {
        curl_easy_setopt(m_Handle, CURLOPT_COOKIE, cookies.data());
    }
}