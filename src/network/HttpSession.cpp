#include "HttpSession.hpp"

namespace MeowTV
{
    HttpResponse HttpSession::Send(HttpRequest request)
    {
        // Copy shared session state into this request while holding the
        // mutex only briefly. The actual network operation is deliberately
        // performed without m_Mutex so multiple requests can run concurrently.
        {
            std::scoped_lock lock(m_Mutex);

            for (const auto& [name, value] : m_DefaultHeaders)
            {
                if (!request.Headers.Contains(name))
                    request.Headers.Add(name, value);
            }

            for (const auto& [name, value] : m_DefaultCookies)
            {
                if (!request.Cookies.Contains(name))
                    request.Cookies.Add(name, value);
            }
        }

        auto response = m_Client.Send(request);

        // Merge response cookies back into the persistent session. Again,
        // the lock covers only the shared collection, not the HTTP transfer.
        {
            std::scoped_lock lock(m_Mutex);

            for (const auto& [name, value] : response.Cookies)
            {
                if (m_IgnoredResponseCookies.contains(name))
                    continue;

                m_DefaultCookies.Set(name, value);
            }
        }

        return response;
    }

    void HttpSession::SetHeader(std::string name, std::string value)
    {
        std::scoped_lock lock(m_Mutex);
        m_DefaultHeaders.Set(std::move(name), std::move(value));
    }

    void HttpSession::RemoveHeader(std::string_view name)
    {
        std::scoped_lock lock(m_Mutex);
        m_DefaultHeaders.Remove(name);
    }

    void HttpSession::SetCookie(std::string name, std::string value)
    {
        std::scoped_lock lock(m_Mutex);
        m_DefaultCookies.Set(std::move(name), std::move(value));
    }

    void HttpSession::RemoveCookie(std::string_view name)
    {
        std::scoped_lock lock(m_Mutex);
        m_DefaultCookies.Remove(name);
    }

    HttpHeaders HttpSession::Headers() const
    {
        std::scoped_lock lock(m_Mutex);
        return m_DefaultHeaders;
    }

    HttpCookies HttpSession::Cookies() const
    {
        std::scoped_lock lock(m_Mutex);
        return m_DefaultCookies;
    }

    void HttpSession::SetHeaders(HttpHeaders headers)
    {
        std::scoped_lock lock(m_Mutex);
        m_DefaultHeaders = std::move(headers);
    }

    void HttpSession::SetCookies(HttpCookies cookies)
    {
        std::scoped_lock lock(m_Mutex);
        m_DefaultCookies = std::move(cookies);
    }

    void HttpSession::IgnoreResponseCookie(std::string name)
    {
        std::scoped_lock lock(m_Mutex);
        m_IgnoredResponseCookies.emplace(std::move(name));
    }
}
