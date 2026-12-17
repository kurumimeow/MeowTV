#include "M3UApi.hpp"
#include "../../core/FiberPool.hpp"
#include "../../network/HttpRequest.hpp"
#include "../../profiles/Profile.hpp"
#include <curl/curl.h>
#include <chrono>
#include <iostream>
#include <string>

namespace MeowTV
{
    M3UApi::M3UApi(const M3UProfile& profile) :
        m_Profile(profile)
    {
    }

    std::optional<std::string> M3UApi::GetPlaylist() const
    {
        std::string url = m_Profile.Url;
        while (!url.empty() && url.back() == '/') {
            url.pop_back();
        }

        return Request(url, ResponseType::Playlist);
    }

    std::optional<std::string> M3UApi::GetXMLTV() const
    {
        std::string url = m_Profile.Url;
        while (!url.empty() && url.back() == '/') {
            url.pop_back();
        }

        const auto xmltvUrl = BuildXMLTVApiUrl(url);
        if (xmltvUrl.empty())
        {
            std::cout << "Cannot determine XMLTV endpoint from the M3U profile URL\n";
            return std::nullopt;
        }

        return Request(xmltvUrl, ResponseType::XMLTV);
    }

    std::optional<std::string> M3UApi::Request(
        std::string_view url,
        ResponseType responseType) const
    {
        if (url.empty())
            return std::nullopt;

        HttpRequest request;
        request.Method = HttpMethod::Get;
        request.Url = std::string(url);
        request.Timeout = 0L;
        request.ConnectTimeout = 15L;
        request.LowSpeedLimit = 1L;
        request.LowSpeedTime = 60L;
        request.ForceIpv4 = true;
        request.RetryIpv4Addresses = true;
        request.AddressConnectTimeoutMs = 10000L;
        request.Headers.Set("Accept", "*/*");
        request.Headers.Set("User-Agent", "VLC/3.0.21 LibVLC/3.0.21");

        constexpr int maximumAttempts = 3;
        const char* requestName = responseType == ResponseType::Playlist
            ? "M3U playlist"
            : "M3U XMLTV EPG";

        for (int attempt = 1; attempt <= maximumAttempts; ++attempt)
        {
            const auto response = m_Http.Send(request);

            std::cout
                << requestName << " request attempt "
                << attempt << '/' << maximumAttempts
                << '\n'
                << "Status: " << response.StatusCode << '\n'
                << "Transport code: " << response.TransportCode << '\n'
                << "Transport error: " << response.TransportError << '\n'
                << "Body size: " << response.Body.size() << '\n';

            if (response.Success())
            {
                if (response.Body.empty())
                {
                    std::cout << requestName << " response body is empty\n";
                    return std::nullopt;
                }

                if (responseType == ResponseType::Playlist &&
                    !response.Body.starts_with("#EXTM3U"))
                {
                    std::cout << "Response is not an M3U playlist\n";
                    return std::nullopt;
                }

                return response.Body;
            }

            const auto curlCode = static_cast<CURLcode>(response.TransportCode);
            const bool retryable =
                curlCode == CURLE_OPERATION_TIMEDOUT ||
                curlCode == CURLE_RECV_ERROR ||
                curlCode == CURLE_PARTIAL_FILE ||
                curlCode == CURLE_GOT_NOTHING ||
                curlCode == CURLE_COULDNT_CONNECT;

            if (!retryable || attempt == maximumAttempts)
                break;

            std::cout << requestName << " request interrupted; retrying...\n";
            FiberPool::YieldFor(std::chrono::seconds(attempt * 2));
        }

        std::cout << "Failed to download " << requestName << '\n';
        return std::nullopt;
    }

    std::string M3UApi::BuildXMLTVApiUrl(std::string_view playlistUrl)
    {
        const auto schemeEnd = playlistUrl.find("://");
        if (schemeEnd == std::string_view::npos)
            return {};

        const auto authorityStart = schemeEnd + 3;
        const auto authorityEnd = playlistUrl.find_first_of("/?#", authorityStart);
        const auto origin = playlistUrl.substr(
            0,
            authorityEnd == std::string_view::npos ? playlistUrl.size() : authorityEnd);
        if (origin.empty())
            return {};

        std::string path;
        std::string username;
        std::string password;
        std::string_view query;

        if (authorityEnd != std::string_view::npos)
        {
            const auto queryStart = playlistUrl.find('?', authorityEnd);
            const auto fragmentStart = playlistUrl.find('#', authorityEnd);
            auto pathEnd = std::string_view::npos;
            if (queryStart != std::string_view::npos)
                pathEnd = queryStart;
            if (fragmentStart != std::string_view::npos &&
                (pathEnd == std::string_view::npos || fragmentStart < pathEnd))
            {
                pathEnd = fragmentStart;
            }
            if (pathEnd == std::string_view::npos)
                pathEnd = playlistUrl.size();

            path = std::string(playlistUrl.substr(authorityEnd, pathEnd - authorityEnd));

            if (queryStart != std::string_view::npos &&
                (fragmentStart == std::string_view::npos || queryStart < fragmentStart))
            {
                const auto queryEnd = fragmentStart == std::string_view::npos
                    ? playlistUrl.size()
                    : fragmentStart;
                query = playlistUrl.substr(queryStart + 1, queryEnd - queryStart - 1);
            }
        }

        while (!query.empty())
        {
            const auto amp = query.find('&');
            const auto parameter = query.substr(0, amp);
            const auto equal = parameter.find('=');
            const auto key = parameter.substr(0, equal);
            const auto value = equal == std::string_view::npos
                ? std::string_view{}
                : parameter.substr(equal + 1);

            if (key == "username")
                username = std::string(value);
            else if (key == "password")
                password = std::string(value);

            if (amp == std::string_view::npos)
                break;
            query.remove_prefix(amp + 1);
        }

        std::string prefix;
        if (path.ends_with("/get.php"))
        {
            const auto endpoint = path.rfind("/get.php");
            const auto candidate = path.substr(0, endpoint);

            // Some servers put credentials in /username/password/get.php.
            // Otherwise preserve an optional deployment prefix.
            const auto firstSlash = candidate.find('/', 1);
            const auto secondSlash = firstSlash == std::string::npos
                ? std::string::npos
                : candidate.find('/', firstSlash + 1);
            const bool looksLikePathCredentials =
                username.empty() && password.empty() &&
                firstSlash != std::string::npos && secondSlash == std::string::npos;

            if (looksLikePathCredentials)
            {
                username = candidate.substr(1, firstSlash - 1);
                password = candidate.substr(firstSlash + 1);
            }
            else
            {
                prefix = candidate;
            }
        }

        std::string result(origin);
        result += prefix;
        result += "/xmltv.php";

        if (!username.empty() || !password.empty())
        {
            result += "?username=";
            result += username;
            result += "&password=";
            result += password;
        }

        return result;
    }
}
