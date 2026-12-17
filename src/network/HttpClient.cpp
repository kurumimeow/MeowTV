#include "HttpClient.hpp"
#include "CurlSession.hpp"
#include "CurlHeaders.hpp"
#include "../core/CancellationContext.hpp"
#include <curl/curl.h>
#include <iostream>
#include <algorithm>
#include <WinSock2.h>
#include <WS2tcpip.h>
#include <Windows.h>

namespace MeowTV
{
    namespace
    {
        struct TransferCancellationState
        {
            const std::atomic_bool* TaskFlag = nullptr;
            const std::atomic_bool* RequestFlag = nullptr;

            bool IsCancellationRequested() const noexcept
            {
                return
                    (TaskFlag && TaskFlag->load(std::memory_order_acquire)) ||
                    (RequestFlag && RequestFlag->load(std::memory_order_acquire));
            }
        };

        int TransferProgressCallback(
            void* clientData,
            curl_off_t,
            curl_off_t,
            curl_off_t,
            curl_off_t)
        {
            const auto* cancellationState = static_cast<const TransferCancellationState*>(clientData);

            return
                cancellationState &&
                cancellationState->IsCancellationRequested()
                ? 1
                : 0;
        }
    }

    std::string HttpClient::BuildUrl(CURL* handle, const HttpRequest& request)
    {
        if (request.Parameters.Empty())
            return request.Url;

        std::string url = request.Url;

        url += url.contains('?') ? '&' : '?';
        url += BuildQuery(handle, request.Parameters);

        return url;
    }

    std::string HttpClient::BuildQuery(CURL* handle, const HttpParameters& parameters)
    {
        std::string query;

        bool first = true;

        for (const auto& [name, value] : parameters)
        {
            if (!first)
                query += '&';

            first = false;

            query += Escape(handle, name);
            query += '=';
            query += Escape(handle, value);
        }

        return query;
    }

    std::string HttpClient::BuildCookieHeader(const HttpCookies& cookies)
    {
        std::string result;

        bool first = true;

        for (const auto& [name, value] : cookies)
        {
            if (!first)
                result += "; ";

            first = false;

            result += name;
            result += '=';
            result += value;
        }

        return result;
    }

    std::string HttpClient::Escape(CURL* handle, std::string_view value)
    {
        if (!handle)
            return std::string(value);

        auto* escaped = curl_easy_escape(handle, value.data(), static_cast<int>(value.size()));

        if (!escaped)
            return std::string(value);

        std::string result(escaped);
        curl_free(escaped);

        return result;
    }

    void HttpClient::ParseCookie(std::string_view value, HttpCookies& cookies)
    {
        auto end = value.find(';');

        if (end != std::string_view::npos)
            value = value.substr(0, end);

        auto equal = value.find('=');

        if (equal == std::string_view::npos)
            return;

        std::string name(value.substr(0, equal));
        std::string cookie(value.substr(equal + 1));

        cookies.Set(std::move(name), std::move(cookie));
    }
    
    size_t HttpClient::WriteCallback(void* contents, size_t size, size_t nmemb, void* userdata)
    {
        auto* body = static_cast<std::string*>(userdata);

        body->append(static_cast<char*>(contents), size * nmemb);

        return size * nmemb;
    }

    size_t HttpClient::HeaderCallback(char* buffer, size_t size, size_t nitems, void* userdata)
    {
        auto* response = static_cast<HttpResponse*>(userdata);

        std::string line(buffer, size * nitems);

        auto colon = line.find(':');

        if (colon == std::string::npos)
            return size * nitems;

        std::string name = line.substr(0, colon);
        std::string value = line.substr(colon + 1);

        value.erase(0, value.find_first_not_of(" \t"));

        while (!value.empty() && (value.back() == '\r' || value.back() == '\n'))
        {
            value.pop_back();
        }

        std::string lowerName = name;

        std::transform(
            lowerName.begin(),
            lowerName.end(),
            lowerName.begin(),
            [](unsigned char character)
            {
                return static_cast<char>(std::tolower(character));
            });

        if (lowerName == "set-cookie")
        {
            ParseCookie(value, response->Cookies);
        }
        else
        {
            response->Headers.Add(std::move(name), std::move(value));
        }

        return size * nitems;
    }

    HttpResponse HttpClient::SendOnce(const HttpRequest& request, std::string_view resolveEntry, long connectTimeoutMs) const
    {
        HttpResponse response;

        // Reuse one CURL easy handle per OS thread. curl_easy_reset()
        // clears request-specific options while preserving libcurl's live
        // connection/DNS/TLS caches on the handle.
        thread_local CurlSession session;

        if (!session.Valid())
            return response;

        session.Reset();

        // URL
        auto url = BuildUrl(session.Get(), request);

        curl_easy_setopt(session.Get(), CURLOPT_URL, url.c_str());

        // Timeout
        if (request.Timeout > 0)
        {
            curl_easy_setopt(session.Get(), CURLOPT_TIMEOUT, request.Timeout);
        }

        if (connectTimeoutMs > 0)
        {
            curl_easy_setopt(session.Get(), CURLOPT_CONNECTTIMEOUT_MS, connectTimeoutMs);
        }

        if (request.LowSpeedLimit > 0 && request.LowSpeedTime > 0)
        {
            curl_easy_setopt(session.Get(), CURLOPT_LOW_SPEED_LIMIT, request.LowSpeedLimit);
            curl_easy_setopt(session.Get(), CURLOPT_LOW_SPEED_TIME, request.LowSpeedTime);
        }

        // Redirects
        curl_easy_setopt(session.Get(), CURLOPT_FOLLOWLOCATION, 1L);

        // Compression
        curl_easy_setopt(session.Get(), CURLOPT_ACCEPT_ENCODING, "");

        // Body callback
        curl_easy_setopt(session.Get(), CURLOPT_WRITEFUNCTION, WriteCallback);
        curl_easy_setopt(session.Get(), CURLOPT_WRITEDATA, &response.Body);

        // Header callback
        curl_easy_setopt(session.Get(), CURLOPT_HEADERFUNCTION, HeaderCallback);
        curl_easy_setopt(session.Get(), CURLOPT_HEADERDATA, &response);

        // HTTP Method
        switch (request.Method)
        {
        case HttpMethod::Get:
            break;

        case HttpMethod::Post:
            curl_easy_setopt(session.Get(), CURLOPT_POST, 1L);
            curl_easy_setopt(session.Get(), CURLOPT_POSTFIELDS, request.Body.c_str());
            curl_easy_setopt(session.Get(), CURLOPT_POSTFIELDSIZE, request.Body.size());

            break;

        case HttpMethod::Put:
            curl_easy_setopt(session.Get(), CURLOPT_CUSTOMREQUEST, "PUT");
            curl_easy_setopt(session.Get(), CURLOPT_POSTFIELDS, request.Body.c_str());
            curl_easy_setopt(session.Get(), CURLOPT_POSTFIELDSIZE, request.Body.size());

            break;

        case HttpMethod::Delete:
            curl_easy_setopt(session.Get(), CURLOPT_CUSTOMREQUEST, "DELETE");

            break;

        case HttpMethod::Patch:
            curl_easy_setopt(session.Get(), CURLOPT_CUSTOMREQUEST, "PATCH");
            curl_easy_setopt(session.Get(), CURLOPT_POSTFIELDS, request.Body.c_str());
            curl_easy_setopt(session.Get(), CURLOPT_POSTFIELDSIZE, request.Body.size());

            break;

        case HttpMethod::Head:
            curl_easy_setopt(session.Get(), CURLOPT_NOBODY, 1L);

            break;
        }

        // Headers
        CurlHeaders headers;

        headers.Add(request.Headers);

        session.SetHeaders(headers);

        // Cookies
        if (!request.Cookies.Empty())
        {
            auto cookies = BuildCookieHeader(request.Cookies);

			session.SetCookies(cookies);
        }

        char errorBuffer[CURL_ERROR_SIZE]{};

        curl_easy_setopt(session.Get(), CURLOPT_ERRORBUFFER, errorBuffer);
        curl_easy_setopt(session.Get(), CURLOPT_VERBOSE, request.Verbose ? 1L : 0L);

        curl_slist* resolveList = nullptr;

        if (!resolveEntry.empty())
        {
            const std::string entry(resolveEntry);

            resolveList = curl_slist_append(nullptr, entry.c_str());

            if (resolveList)
            {
                curl_easy_setopt(session.Get(), CURLOPT_RESOLVE, resolveList);
            }
        }

        if (request.ForceIpv4)
        {
            curl_easy_setopt(session.Get(), CURLOPT_IPRESOLVE, CURL_IPRESOLVE_V4);
        }

        // Cooperative cancellation for both the background provider task
        // and an individual request (used by MAG pagination).
        TransferCancellationState cancellationState{
            CancellationContext::CurrentFlag(),
            request.CancellationFlag };

        const bool hasCancellationFlag = cancellationState.TaskFlag || cancellationState.RequestFlag;

        if (hasCancellationFlag)
        {
            // libcurl calls XFERINFO while resolving/connecting/transferring.
            // Returning non-zero aborts curl_easy_perform().
            curl_easy_setopt(session.Get(), CURLOPT_NOPROGRESS, 0L);

            curl_easy_setopt(session.Get(), CURLOPT_XFERINFOFUNCTION, TransferProgressCallback);

            curl_easy_setopt(session.Get(), CURLOPT_XFERINFODATA, &cancellationState);
        }

        // Execute
        const auto result =
            cancellationState.IsCancellationRequested()
            ? CURLE_ABORTED_BY_CALLBACK
            : curl_easy_perform(session.Get());

        if (resolveList)
        {
            // Remove the pointer from the CURL handle before freeing the list.
            curl_easy_setopt(session.Get(), CURLOPT_RESOLVE, nullptr);

            curl_slist_free_all(resolveList);
        }

        response.TransportCode = static_cast<int>(result);

        curl_easy_getinfo(session.Get(), CURLINFO_RESPONSE_CODE, &response.StatusCode);

        char* effectiveUrl = nullptr;

        // Read the HTTP status even when curl_easy_perform() reports a transport error.
        curl_easy_getinfo(session.Get(), CURLINFO_EFFECTIVE_URL, &effectiveUrl);

        if (effectiveUrl)
        {
            response.EffectiveUrl = effectiveUrl;
        }

        // Request timings
        curl_easy_getinfo(session.Get(), CURLINFO_NAMELOOKUP_TIME, &response.NameLookupTime);
        curl_easy_getinfo(session.Get(), CURLINFO_CONNECT_TIME, &response.ConnectTime);
        curl_easy_getinfo(session.Get(), CURLINFO_STARTTRANSFER_TIME, &response.StartTransferTime);
        curl_easy_getinfo(session.Get(), CURLINFO_TOTAL_TIME, &response.TotalTime);

        if (result != CURLE_OK)
        {
            if (errorBuffer[0] != '\0')
            {
                response.TransportError = errorBuffer;
            }
            else
            {
                response.TransportError = curl_easy_strerror(result);
            }
        }

        return response;
    }

    HttpResponse HttpClient::Send(const HttpRequest& request) const
    {
        const auto isCancellationRequested =
            [&request]()
            {
                return
                    CancellationContext::IsCancellationRequested() ||
                    (request.CancellationFlag &&
                        request.CancellationFlag->load(std::memory_order_acquire));
            };

        // Ordinary M3U/Xtream/API requests continue using libcurl's normal DNS behaviour.
        if (!request.RetryIpv4Addresses)
        {
            return SendOnce(request, {}, request.ConnectTimeout * 1000L);
        }

        const auto target = ParseUrlTarget(request.Url);

        if (!target)
        {
            return SendOnce(request, {}, request.ConnectTimeout * 1000L);
        }

        // Use cached dynamically resolved candidates first.
        auto addresses = GetIpv4Addresses(target->Host, false);

        // DNS resolution failed. Fall back to normal libcurl resolution.
        if (addresses.empty())
        {
            return SendOnce(request, {}, request.ConnectTimeout * 1000L);
        }

        HttpResponse lastResponse;

        const auto tryAddresses =
            [&](const std::vector<std::string>& candidates)
            {
                for (const auto& address : candidates)
                {
                    if (isCancellationRequested())
                        return true;

                    std::string resolveEntry;

                    resolveEntry.reserve(
                        target->Host.size() +
                        target->Port.size() +
                        address.size() +
                        2);

                    resolveEntry += target->Host;
                    resolveEntry += ':';
                    resolveEntry += target->Port;
                    resolveEntry += ':';
                    resolveEntry += address;

                    lastResponse = SendOnce(request, resolveEntry, request.AddressConnectTimeoutMs);

                    const auto transportCode = static_cast<CURLcode>(lastResponse.TransportCode);

                    // Only a completely successful curl transfer proves that this address worked.
                    if (transportCode == CURLE_OK)
                    {
                        // Promote the working address.
                        {
                            std::scoped_lock lock(m_DnsMutex);

                            auto& cachedAddresses = m_Ipv4Cache[target->Host];

                            const auto iterator =
                                std::find(cachedAddresses.begin(), cachedAddresses.end(), address);

                            if (iterator != cachedAddresses.end() &&
                                iterator != cachedAddresses.begin())
                            {
                                std::iter_swap(cachedAddresses.begin(), iterator);
                            }
                        }

                        return true;
                    }

                    const bool retryableFailure =
                        transportCode == CURLE_COULDNT_CONNECT ||
                        transportCode == CURLE_OPERATION_TIMEDOUT ||
                        transportCode == CURLE_COULDNT_RESOLVE_HOST ||
                        transportCode == CURLE_RECV_ERROR ||
                        transportCode == CURLE_PARTIAL_FILE ||
                        transportCode == CURLE_GOT_NOTHING;

                    std::cout
                        << "Resolved address failed\n"
                        << "Address: "
                        << address
                        << '\n'
                        << "HTTP status: "
                        << lastResponse.StatusCode
                        << '\n'
                        << "CURL code: "
                        << lastResponse.TransportCode
                        << '\n'
                        << "CURL error: "
                        << lastResponse.TransportError
                        << '\n'
                        << "Received bytes: "
                        << lastResponse.Body.size()
                        << '\n';

                    // HTTP 200 does not make a timed-out or partial transfer successful.
                    if (retryableFailure)
                        continue;

                    // A complete HTTP-level error normally has CURLE_OK and was already handled above.
                    // Stop only for an unexpected non-retryable transport error.
                    return true;
                }

                return false;
            };

        if (tryAddresses(addresses))
            return lastResponse;

        if (isCancellationRequested())
            return lastResponse;

        // Every cached address failed. Refresh DNS once and try any newly returned addresses.
        const auto refreshedAddresses = GetIpv4Addresses(target->Host, true);

        std::vector<std::string> newAddresses;

        for (const auto& address : refreshedAddresses)
        {
            if (std::find(addresses.begin(), addresses.end(), address) == addresses.end())
            {
                newAddresses.push_back(address);
            }
        }

        if (!newAddresses.empty())
            tryAddresses(newAddresses);

        return lastResponse;
    }

    std::optional<MeowTV::HttpClient::UrlTarget>
        MeowTV::HttpClient::ParseUrlTarget(std::string_view url)
    {
        auto* parsedUrl = curl_url();

        if (!parsedUrl)
            return std::nullopt;

        const std::string urlString(url);

        if (curl_url_set(parsedUrl, CURLUPART_URL, urlString.c_str(), 0) != CURLUE_OK)
        {
            curl_url_cleanup(parsedUrl);
            return std::nullopt;
        }

        char* host = nullptr;
        char* port = nullptr;

        const auto hostResult = curl_url_get(parsedUrl, CURLUPART_HOST, &host, 0);

        // CURLU_DEFAULT_PORT returns 80 for HTTP, 443 for HTTPS, or the URL's explicit port.
        const auto portResult = curl_url_get(parsedUrl, CURLUPART_PORT, &port, CURLU_DEFAULT_PORT);

        if (hostResult != CURLUE_OK ||
            portResult != CURLUE_OK ||
            !host ||
            !port)
        {
            if (host)
                curl_free(host);

            if (port)
                curl_free(port);

            curl_url_cleanup(parsedUrl);
            return std::nullopt;
        }

        UrlTarget result;
        result.Host = host;
        result.Port = port;

        curl_free(host);
        curl_free(port);
        curl_url_cleanup(parsedUrl);

        return result;
    }

    std::vector<std::string>
        MeowTV::HttpClient::ResolveIpv4Addresses(std::string_view hostname)
    {
        std::vector<std::string> addresses;

        const std::string host(hostname);

        IN_ADDR numericAddress{};

        if (InetPtonA(AF_INET, host.c_str(), &numericAddress) == 1)
        {
            addresses.push_back(host);
            return addresses;
        }

        addrinfo* result = nullptr;

        // Deliberately do not restrict the resolver here.
        // Let Windows return its complete result list, then
        // filter IPv4 addresses below.
        const int status = getaddrinfo(host.c_str(), "80", nullptr, &result);

        if (status != 0)
        {
            std::cout
                << "getaddrinfo failed for "
                << host
                << ", status: "
                << status
                << '\n';

            return addresses;
        }

        for (auto* current = result; current; current = current->ai_next)
        {
            std::cout
                << "getaddrinfo entry:"
                << " family=" << current->ai_family
                << " socktype=" << current->ai_socktype
                << " protocol=" << current->ai_protocol
                << '\n';

            if (current->ai_family != AF_INET || !current->ai_addr)
            {
                continue;
            }

            const auto* socketAddress = reinterpret_cast<const sockaddr_in*>(current->ai_addr);

            char buffer[INET_ADDRSTRLEN]{};

            if (!InetNtopA(AF_INET, &socketAddress->sin_addr, buffer, sizeof(buffer)))
            {
                continue;
            }

            std::string address(buffer);

            if (std::find(addresses.begin(), addresses.end(), address) == addresses.end())
            {
                addresses.push_back(std::move(address));
            }
        }

        if (result)
            freeaddrinfo(result);

        std::cout
            << "IPv4 candidates for "
            << host
            << ":\n";

        for (const auto& address : addresses)
        {
            std::cout
                << "  "
                << address
                << '\n';
        }

        return addresses;
    }

    std::vector<std::string>
        MeowTV::HttpClient::GetIpv4Addresses(const std::string& hostname, bool refresh) const
    {
        if (!refresh)
        {
            std::scoped_lock lock(m_DnsMutex);

            const auto iterator = m_Ipv4Cache.find(hostname);

            if (iterator != m_Ipv4Cache.end())
                return iterator->second;
        }

        auto addresses = ResolveIpv4Addresses(hostname);

        if (!addresses.empty())
        {
            std::scoped_lock lock(m_DnsMutex);

            m_Ipv4Cache[hostname] = addresses;
        }

        return addresses;
    }
}