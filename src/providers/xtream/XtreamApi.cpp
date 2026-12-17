#include "XtreamApi.hpp"
#include "../../core/FiberPool.hpp"
#include "../../profiles/Profile.hpp"
#include <format>
#include <iostream>
#include <chrono>

namespace MeowTV
{
    XtreamApi::XtreamApi(const XtreamProfile& profile) :
        m_Profile(profile)
    {
    }

    std::optional<nlohmann::json> XtreamApi::GetLiveCategories() const
    {
        return Request("get_live_categories");
    }

    std::optional<nlohmann::json> XtreamApi::GetLiveStreams(std::string_view categoryId) const
    {
        HttpParameters parameters;

        if (!categoryId.empty())
            parameters.Add("category_id", std::string(categoryId));

        return Request("get_live_streams", parameters);
    }

    std::optional<nlohmann::json> XtreamApi::GetVodCategories() const
    {
        return Request("get_vod_categories");
    }

    std::optional<nlohmann::json> XtreamApi::GetVodStreams(std::string_view categoryId) const
    {
        HttpParameters parameters;

        if (!categoryId.empty())
            parameters.Add("category_id", std::string(categoryId));

        return Request("get_vod_streams", parameters);
    }

    std::optional<nlohmann::json> XtreamApi::GetVodInfo(std::string_view vodId) const
    {
        HttpParameters parameters;

        parameters.Add("vod_id", std::string(vodId));

        return Request("get_vod_info", parameters);
    }

    std::optional<nlohmann::json> XtreamApi::GetSeriesCategories() const
    {
        return Request("get_series_categories");
    }

    std::optional<nlohmann::json> XtreamApi::GetSeries(std::string_view categoryId) const
    {
        HttpParameters parameters;

        if (!categoryId.empty())
            parameters.Add("category_id", std::string(categoryId));

        return Request("get_series", parameters);
    }

    std::optional<nlohmann::json> XtreamApi::GetSeriesInfo(std::string_view seriesId) const
    {
        HttpParameters parameters;

        parameters.Add("series_id", std::string(seriesId));

        return Request("get_series_info", parameters);
    }

    std::optional<std::string> XtreamApi::GetXMLTV() const
    {
        // xmltv.php is a separate endpoint, not a player_api.php action.
        return RequestEndpoint("xmltv.php", {});
    }

    std::optional<nlohmann::json> XtreamApi::GetSimpleDataTable(
        std::string_view streamId) const
    {
        if (streamId.empty())
            return std::nullopt;

        HttpParameters parameters;
        parameters.Add("stream_id", std::string(streamId));
        return Request("get_simple_data_table", parameters);
    }

    std::optional<nlohmann::json> XtreamApi::Request(
        std::string_view action,
        const HttpParameters& parameters) const
    {
        const auto response =
            RequestEndpoint("player_api.php", action, parameters);

        if (!response || response->empty())
            return std::nullopt;

        auto json = nlohmann::json::parse(*response, nullptr, false);
        if (json.is_discarded())
            return std::nullopt;

        return json;
    }

    std::optional<std::string> XtreamApi::RequestEndpoint(
        std::string_view endpoint,
        std::string_view action,
        const HttpParameters& parameters) const
    {
        std::string server = m_Profile.Server;
        while (!server.empty() && server.back() == '/') {
            server.pop_back();
        }

        HttpRequest request;

        request.Method = HttpMethod::Get;
        request.Url = std::format("{}/{}", server, endpoint);

        request.Timeout = 0L;
        request.ConnectTimeout = 15L;
        request.LowSpeedLimit = 1L;
        request.LowSpeedTime = 60L;
        request.ForceIpv4 = true;
        request.RetryIpv4Addresses = true;
        request.AddressConnectTimeoutMs = 10000L;

        request.Headers.Set("User-Agent", "VLC/3.0.21 LibVLC/3.0.21");
        request.Headers.Set(
            "Accept",
            endpoint == "xmltv.php"
                ? "application/xml, text/xml, text/plain, */*"
                : "application/json, text/plain, */*");
        request.Headers.Set("Connection", "close");

        request.Parameters.Add("username", m_Profile.Username);
        request.Parameters.Add("password", m_Profile.Password);
        if (!action.empty())
            request.Parameters.Add("action", std::string(action));

        for (const auto& [name, value] : parameters)
            request.Parameters.Add(name, value);

        constexpr int maximumAttempts = 3;

        for (int attempt = 1; attempt <= maximumAttempts; ++attempt)
        {
            const auto response = m_Http.Send(request);

            std::cout
                << "Xtream request attempt "
                << attempt << '/' << maximumAttempts
                << " endpoint=" << endpoint;
            if (!action.empty())
                std::cout << " action=" << action;
            std::cout
                << '\n'
                << "Status: " << response.StatusCode << '\n'
                << "Transport code: " << response.TransportCode << '\n'
                << "Transport error: " << response.TransportError << '\n'
                << "Body size: " << response.Body.size() << '\n';

            if (response.Success())
                return response.Body;

            const auto curlCode =
                static_cast<CURLcode>(response.TransportCode);

            const bool retryable =
                curlCode == CURLE_OPERATION_TIMEDOUT ||
                curlCode == CURLE_RECV_ERROR ||
                curlCode == CURLE_PARTIAL_FILE ||
                curlCode == CURLE_GOT_NOTHING ||
                curlCode == CURLE_COULDNT_CONNECT;

            if (!retryable || attempt == maximumAttempts)
                break;

            std::cout << "Xtream request failed; retrying...\n";
            FiberPool::YieldFor(std::chrono::seconds(attempt * 2));
        }

        return std::nullopt;
    }
}