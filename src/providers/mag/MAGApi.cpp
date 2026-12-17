#include "MAGApi.hpp"
#include "../../core/FiberPool.hpp"
#include "../../utils/Hash.hpp"
#include "../../profiles/Profile.hpp"
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <format>
#include <iostream>
#include <limits>
#include <unordered_set>
#include <random>

namespace
{
    std::string GenerateCharacters(std::size_t length, std::string_view characters)
    {
        if (characters.empty())
            return {};

        thread_local std::mt19937 generator(std::random_device{}());

        std::uniform_int_distribution<std::size_t> distribution(0, characters.size() - 1);

        std::string result;
        result.reserve(length);

        for (std::size_t index = 0; index < length; ++index)
        {
            result.push_back(characters[distribution(generator)]);
        }

        return result;
    }

    std::string CleanStreamCommand(std::string value)
    {
        const auto isSpace = [](unsigned char character)
            {
                return std::isspace(character) != 0;
            };

        value.erase(
            value.begin(),
            std::find_if_not(value.begin(), value.end(), isSpace));

        value.erase(
            std::find_if_not(value.rbegin(), value.rend(), isSpace).base(),
            value.end());

        for (;;)
        {
            std::string lower = value;

            std::transform(
                lower.begin(),
                lower.end(),
                lower.begin(),
                [](unsigned char character)
                {
                    return static_cast<char>(std::tolower(character));
                });

            std::size_t prefixLength = 0;

            if (lower.starts_with("ffmpeg "))
                prefixLength = 7;
            else if (lower.starts_with("ffrt "))
                prefixLength = 5;
            else if (lower.starts_with("auto "))
                prefixLength = 5;

            if (prefixLength == 0)
                break;

            value.erase(0, prefixLength);

            value.erase(
                value.begin(),
                std::find_if_not(value.begin(), value.end(), isSpace));
        }

        return value;
    }

    bool IsDirectStreamUrl(std::string_view value)
    {
        return value.starts_with("http://") ||
            value.starts_with("https://") ||
            value.starts_with("rtmp://") ||
            value.starts_with("rtsp://") ||
            value.starts_with("udp://");
    }

    std::optional<std::string> GetQueryParameter(std::string_view url, std::string_view name)
    {
        const auto questionMark = url.find('?');

        if (questionMark == std::string_view::npos)
            return std::nullopt;

        auto queryEnd = url.find('#', questionMark + 1);

        if (queryEnd == std::string_view::npos)
            queryEnd = url.size();

        std::size_t parameterBegin = questionMark + 1;

        while (parameterBegin < queryEnd)
        {
            auto parameterEnd = url.find('&', parameterBegin);

            if (parameterEnd == std::string_view::npos || parameterEnd > queryEnd)
            {
                parameterEnd = queryEnd;
            }

            const auto parameter = url.substr(parameterBegin, parameterEnd - parameterBegin);

            const auto equals = parameter.find('=');

            const auto parameterName = parameter.substr(0, equals);

            if (parameterName == name)
            {
                if (equals == std::string_view::npos)
                    return std::string{};

                return std::string(parameter.substr(equals + 1));
            }

            if (parameterEnd == queryEnd)
                break;

            parameterBegin = parameterEnd + 1;
        }

        return std::nullopt;
    }

    std::string SetQueryParameter(std::string_view url, std::string_view name, std::string_view value)
    {
        const auto fragmentPosition = url.find('#');

        const auto urlEnd =
            fragmentPosition == std::string_view::npos
            ? url.size()
            : fragmentPosition;

        const auto questionMark = url.find('?');

        std::string result;

        if (questionMark == std::string_view::npos || questionMark > urlEnd)
        {
            result.reserve(url.size() + name.size() + value.size() + 2);

            result.append(url.substr(0, urlEnd));

            result += '?';
            result.append(name);
            result += '=';
            result.append(value);

            if (fragmentPosition != std::string_view::npos)
            {
                result.append(url.substr(fragmentPosition));
            }

            return result;
        }

        result.reserve(url.size() + value.size());

        result.append(url.substr(0, questionMark + 1));

        bool found = false;
        bool first = true;

        std::size_t parameterBegin = questionMark + 1;

        while (parameterBegin < urlEnd)
        {
            auto parameterEnd = url.find('&', parameterBegin);

            if (parameterEnd == std::string_view::npos || parameterEnd > urlEnd)
            {
                parameterEnd = urlEnd;
            }

            const auto parameter = url.substr(parameterBegin, parameterEnd - parameterBegin);

            const auto equals = parameter.find('=');

            const auto parameterName = parameter.substr(0, equals);

            if (!first)
                result += '&';

            if (parameterName == name)
            {
                result.append(name);
                result += '=';
                result.append(value);

                found = true;
            }
            else
            {
                result.append(parameter);
            }

            first = false;

            if (parameterEnd == urlEnd)
                break;

            parameterBegin = parameterEnd + 1;
        }

        if (!found)
        {
            if (!first)
                result += '&';

            result.append(name);
            result += '=';
            result.append(value);
        }

        if (fragmentPosition != std::string_view::npos)
        {
            result.append(url.substr(fragmentPosition));
        }

        return result;
    }


}

namespace MeowTV
{
    MAGApi::MAGApi(const MAGProfile& profile) :
        m_Profile(profile)
    {
        m_Http.SetHeader("Accept", "*/*");

        m_Http.SetHeader(
            "User-Agent",
            "Mozilla/5.0 (QtEmbedded; U; Linux; C) "
            "AppleWebKit/533.3 (KHTML, like Gecko) "
            "MAG200 stbapp ver: 2 rev: 250 "
            "Safari/533.3");

        m_Http.SetHeader(
            "X-User-Agent",
            "Model: MAG250; Link: WiFi");

        m_Http.SetHeader(
            "Accept-Language",
            "en-US,en;q=0.5");

        m_Http.SetHeader("Pragma", "no-cache");
        // m_Http.SetHeader("Connection", "Close");

        // The MAG token is managed explicitly by MAGApi. A Set-Cookie token
        // returned by one concurrent request must never become the default
        // token of another request.
        m_Http.IgnoreResponseCookie("token");

        std::string encodedMac = m_Profile.MacAddress;
        std::size_t position = 0;

        while ((position = encodedMac.find(':', position)) != std::string::npos)
        {
            encodedMac.replace(position, 1, "%3A");
            position += 3;
        }

        m_Http.SetCookie("mac", encodedMac);
        m_Http.SetCookie("stb_lang", "en");
        m_Http.SetCookie("timezone", "Europe%2FLondon");
    }

    bool MAGApi::Authenticate(bool rediscoverEndpoint)
    {
        // A new authentication attempt is always allowed.
        // We intentionally do not keep a Retry-After based cooldown.
        m_RateLimited.store(false, std::memory_order_release);

        std::scoped_lock authenticationLock(m_AuthenticationMutex);
        return AuthenticateImpl(rediscoverEndpoint);
    }

    bool MAGApi::AuthenticateImpl(bool rediscoverEndpoint)
    {
        std::string knownEndpoint;

        {
            std::scoped_lock stateLock(m_StateMutex);
            knownEndpoint = m_Endpoint;
        }

        if (!rediscoverEndpoint && knownEndpoint.empty())
            rediscoverEndpoint = true;

        // For a normal token refresh keep the previous session published
        // until the new handshake succeeds. Existing concurrent requests can
        // therefore finish using a consistent old token instead of seeing a
        // half-cleared session.
        if (rediscoverEndpoint)
        {
            std::scoped_lock stateLock(m_StateMutex);
            m_Endpoint.clear();
            m_Token.clear();
            m_Random.clear();
            m_ProfileInfo = nlohmann::json{};
        }

        if (!Handshake(rediscoverEndpoint))
            return false;

        std::cout << "MAG loading profile...\n";

        if (!GetProfile())
        {
            std::cout << "MAG profile failed\n";
            return false;
        }

        {
            std::scoped_lock stateLock(m_StateMutex);
            ++m_AuthenticationGeneration;
        }

        std::cout << "MAG profile loaded\n";
        return true;
    }

    bool MAGApi::Reauthenticate(std::uint64_t failedGeneration)
    {
        // Once the current operation receives HTTP 429, do not let every
        // stale concurrent request start another handshake.
        if (m_RateLimited.load(std::memory_order_acquire))
            return false;

        std::scoped_lock authenticationLock(m_AuthenticationMutex);

        if (m_RateLimited.load(std::memory_order_acquire))
            return false;

        {
            std::scoped_lock stateLock(m_StateMutex);

            // Another request already refreshed the session while this fiber
            // was waiting for the authentication lock.
            if (m_AuthenticationGeneration != failedGeneration)
                return true;
        }

        return AuthenticateImpl(false);
    }

    MAGApi::SessionSnapshot MAGApi::GetSessionSnapshot() const
    {
        std::scoped_lock lock(m_StateMutex);

        return {
            m_Endpoint,
            m_Token,
            m_Random,
            m_AuthenticationGeneration
        };
    }

    std::string MAGApi::GenerateToken()
    {
        return GenerateCharacters(
            32,
            "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
            "0123456789");
    }

    std::string MAGApi::GenerateRandom()
    {
        return GenerateCharacters(
            40,
            "0123456789abcdef");
    }

    const nlohmann::json& MAGApi::ProfileInfo() const
    {
        return m_ProfileInfo;
    }

    std::optional<nlohmann::json> MAGApi::GetLiveCategories()
    {
        const auto session = GetSessionSnapshot();

        if (session.Endpoint.empty() || session.Token.empty())
            return std::nullopt;

        return Request(session.Endpoint, "itv", "get_genres");
    }

    std::optional<nlohmann::json> MAGApi::GetLiveChannels(std::string_view categoryId)
    {
        HttpParameters parameters;

        parameters.Add("genre", std::string(categoryId));

        return GetOrderedList("itv", parameters);
    }

    std::optional<nlohmann::json> MAGApi::GetAllLiveChannels()
    {
        const auto session = GetSessionSnapshot();

        if (session.Endpoint.empty() || session.Token.empty())
        {
            return std::nullopt;
        }

        const auto response = Request(session.Endpoint, "itv", "get_all_channels");

        if (!response)
            return std::nullopt;

        if (response->is_object())
        {
            const auto dataIt = response->find("data");

            if (dataIt != response->end() && dataIt->is_array())
            {
                return *dataIt;
            }

            return std::nullopt;
        }

        if (response->is_array())
            return *response;

        return std::nullopt;
    }

    std::optional<nlohmann::json> MAGApi::GetEPGInfo()
    {
		const auto session = GetSessionSnapshot();

		if (session.Endpoint.empty() || session.Token.empty())
			return std::nullopt;

        return Request(session.Endpoint, "itv", "get_epg_info");
    }

	std::optional<nlohmann::json> MAGApi::GetShortEPG(std::string_view channelId)
	{
        const auto session = GetSessionSnapshot();

        if (session.Endpoint.empty() || session.Token.empty())
            return std::nullopt;

		HttpParameters parameters;

		parameters.Add("ch_id", std::string(channelId));

		return Request(session.Endpoint, "itv", "get_short_epg", parameters);
	}

    std::optional<nlohmann::json> MAGApi::GetVodCategories()
    {
        const auto session = GetSessionSnapshot();

        if (session.Endpoint.empty() || session.Token.empty())
            return std::nullopt;

        return Request(session.Endpoint, "vod", "get_categories");
    }

    std::optional<nlohmann::json> MAGApi::GetVodItems(std::string_view categoryId)
    {
        HttpParameters parameters;

        parameters.Add("category", std::string(categoryId));

        return GetOrderedList("vod", parameters);
    }

    std::optional<nlohmann::json> MAGApi::SearchVodItem(std::string_view query)
    {
        HttpParameters parameters;

        parameters.Add("category", "*");
        parameters.Add("search", std::string(query));

        return GetOrderedList("vod", parameters, 2);
    }

    std::optional<nlohmann::json> MAGApi::GetVodFiles(std::string_view movieId)
    {
        if (movieId.empty())
            return std::nullopt;

        HttpParameters parameters;

        parameters.Add("movie_id", std::string(movieId));

        return GetOrderedList("vod", parameters, 1);
    }

    std::optional<nlohmann::json> MAGApi::GetVodSeasons(std::string_view movieId)
    {
        if (movieId.empty())
            return std::nullopt;

        HttpParameters parameters;

        parameters.Add("movie_id", std::string(movieId));

        return GetOrderedList("vod", parameters, 2);
    }

    std::optional<nlohmann::json> MAGApi::GetVodEpisodes(std::string_view movieId, std::string_view seasonId)
    {
        if (movieId.empty() || seasonId.empty())
            return std::nullopt;

        HttpParameters parameters;

        parameters.Add("movie_id", std::string(movieId));
        parameters.Add("season_id", std::string(seasonId));
        parameters.Add("episode_id", "0");

        return GetOrderedList("vod", parameters, 2);
    }

    std::optional<nlohmann::json> MAGApi::GetVodEpisodeFiles(std::string_view videoId, std::string_view seasonId, std::string_view episodeId)
    {
        if (videoId.empty() || seasonId.empty() || episodeId.empty())
        {
            return std::nullopt;
        }

        HttpParameters parameters;

        /*
         * The provider JSON calls it video_id, while the
         * Stalker request calls it movie_id.
         */
        parameters.Add("movie_id", std::string(videoId));
        parameters.Add("season_id", std::string(seasonId));
        parameters.Add("episode_id", std::string(episodeId));

        return GetOrderedList("vod", parameters, 1);
    }

    std::optional<nlohmann::json> MAGApi::GetSeriesCategories()
    {
        const auto session = GetSessionSnapshot();

        if (session.Endpoint.empty() || session.Token.empty())
            return std::nullopt;

        return Request(session.Endpoint, "series", "get_categories");
    }

    std::optional<nlohmann::json> MAGApi::GetSeriesItems(std::string_view categoryId)
    {
        HttpParameters parameters;

        parameters.Add("category", std::string(categoryId));

        return GetOrderedList("series", parameters);
    }

    std::optional<nlohmann::json> MAGApi::SearchSeriesItem(std::string_view query)
    {
        HttpParameters parameters;

        parameters.Add("category", "*");
        parameters.Add("search", std::string(query));

        return GetOrderedList("series", parameters, 2);
    }

    std::optional<nlohmann::json> MAGApi::GetSeasons(std::string_view seriesId)
    {
        if (seriesId.empty())
            return std::nullopt;

        HttpParameters parameters;

        parameters.Add("movie_id", std::string(seriesId));
        parameters.Add("season_id", "0");
        parameters.Add("episode_id", "0");

        return GetOrderedList("series", parameters, 2);
    }

    std::optional<nlohmann::json> MAGApi::GetEpisodes(std::string_view seriesId, std::string_view seasonId)
    {
        if (seriesId.empty() || seasonId.empty())
            return std::nullopt;

        HttpParameters parameters;

        parameters.Add("movie_id", std::string(seriesId));
        parameters.Add("season_id", std::string(seasonId));
        parameters.Add("episode_id", "0");

        return GetOrderedList("series", parameters, 2);
    }

    std::string MAGApi::CreateLink(std::string_view type, std::string_view command, std::string_view series)
    {
        const auto session = GetSessionSnapshot();

        if (session.Endpoint.empty() || session.Token.empty() || command.empty())
        {
            return {};
        }

        // Remove prefixes such as: ffmpeg, ffrt, auto
        const std::string originalUrl = CleanStreamCommand(std::string(command));

        const bool originalIsDirectUrl = IsDirectStreamUrl(originalUrl);

        // Always call create_link, including when cmd already contains a complete HTTP URL.
        HttpParameters parameters;

        // Send the original command unchanged. Some portals require the original ffmpeg/ffrt/auto prefix.
        parameters.Add("cmd", std::string(command));

        if (!series.empty())
        {
            parameters.Add("series", std::string(series));
        }

        const auto response =
            Request(
                session.Endpoint,
                type,
                "create_link",
                parameters);

        std::string generatedUrl;

        if (response)
        {
            std::cout
                << response->dump()
                << '\n';

            if (response->is_object())
            {
                generatedUrl = response->value("cmd", std::string{});

                if (generatedUrl.empty())
                {
                    generatedUrl = response->value("url", std::string{});
                }
            }
            else if (response->is_string())
            {
                generatedUrl = response->get<std::string>();
            }

            generatedUrl = CleanStreamCommand(std::move(generatedUrl));
        }

        // create_link returned nothing usable.
        // The original command may already contain a complete playable URL, so use it as a fallback.
        // Encoded commands and other non-URL commands cannot be played directly.
        if (generatedUrl.empty())
        {
            if (originalIsDirectUrl)
            {
                std::cout
                    << "MAG create_link returned an empty URL; "
                    "using original URL\n";

                return originalUrl;
            }

            return {};
        }

        // For encoded VOD/series commands there is no original URL to repair.
        // Use the create_link result directly.
        if (!originalIsDirectUrl)
        {
            std::cout
                << "MAG generated link: "
                << generatedUrl
                << '\n';

            return generatedUrl;
        }


        // The original command contained an HTTP URL,
        // but create_link returned something that is not an HTTP URL.
        // Prefer the known original URL.
        if (!IsDirectStreamUrl(generatedUrl))
        {
            std::cout
                << "MAG create_link returned a non-URL value; "
                "using original URL\n";

            return originalUrl;
        }

        // Some portals generate a fresh play_token but lose
        // the stream ID:
        //
        // Original:
        //   stream=1299840
        //
        // Generated:
        //   stream=

        // Keep the generated URL as the base because it
        // contains the fresh play_token and possibly sn2=.
        // Repair only the missing stream value.
        const auto originalStream = GetQueryParameter(originalUrl, "stream");
        const auto generatedStream = GetQueryParameter(generatedUrl, "stream");

        const bool originalHasStream = originalStream.has_value() && !originalStream->empty();
        const bool generatedLostStream = !generatedStream.has_value() || generatedStream->empty();

        if (originalHasStream && generatedLostStream)
        {
            generatedUrl = SetQueryParameter(generatedUrl, "stream", *originalStream);

            std::cout
                << "MAG restored stream value from "
                "original URL\n";
        }

        std::cout
            << "MAG final link: "
            << generatedUrl
            << '\n';

        return generatedUrl;
    }

    std::optional<nlohmann::json> MAGApi::GetOrderedList(
        std::string_view type,
        const HttpParameters& parameters,
        std::size_t requestConcurrency)
    {
        // A 429 is handled by this pagination operation only. There is no
        // Retry-After based local cooldown.
        m_RateLimited.store(false, std::memory_order_release);

        struct RateLimitResetGuard
        {
            std::atomic_bool& Flag;

            ~RateLimitResetGuard()
            {
                Flag.store(false, std::memory_order_release);
            }
        } rateLimitReset{ m_RateLimited };

        requestConcurrency = std::max<std::size_t>(1, requestConcurrency);

        std::size_t currentConcurrency = requestConcurrency;

        const auto session = GetSessionSnapshot();

        if (session.Endpoint.empty() || session.Token.empty())
        {
            return std::nullopt;
        }

        constexpr int maximumAttempts = 3;
        constexpr int noPage = std::numeric_limits<int>::max();

        const std::string endpoint = session.Endpoint;

        const std::string requestType(type);

        struct PageFetchResult
        {
            std::optional<nlohmann::json> Response;
            long StatusCode = 0;
            bool Cancelled = false;
        };

        const auto fetchPage =
            [this,
            endpoint,
            requestType,
            parameters,
            maximumAttempts](
                int page,
                const std::atomic_bool* requestCancellationFlag,
                auto&& onEmptyPage,
                auto&& onRateLimited)
            -> PageFetchResult
            {
                auto pageParameters = parameters;

                pageParameters.Add("p", std::to_string(page));

                PageFetchResult result;

                for (int attempt = 1; attempt <= maximumAttempts; ++attempt)
                {
                    if (requestCancellationFlag && requestCancellationFlag->load(std::memory_order_acquire))
                    {
                        result.Cancelled = true;
                        return result;
                    }

                    long statusCode = 0;

                    auto response =
                        Request(
                            endpoint,
                            requestType,
                            "get_ordered_list",
                            pageParameters,
                            &statusCode,
                            true,
                            true,
                            requestCancellationFlag);

                    result.StatusCode = statusCode;

                    if (requestCancellationFlag && requestCancellationFlag->load(std::memory_order_acquire))
                    {
                        result.Cancelled = true;
                        return result;
                    }

                    if (response && response->is_object())
                    {
                        const auto dataIterator = response->find("data");

                        if (dataIterator != response->end() &&
                            dataIterator->is_array() &&
                            dataIterator->empty())
                        {
                            onEmptyPage(page);
                        }

                        result.Response = std::move(response);

                        return result;
                    }

                    // HTTP 429 is not retried at the same concurrency. The
                    // scheduler halves the concurrency and retries this page
                    // as the first page of the next batch.
                    if (statusCode == 429)
                    {
                        onRateLimited(page);
                        return result;
                    }

                    std::cout
                        << "MAG page request failed"
                        << " type=" << requestType
                        << " page=" << page
                        << " attempt=" << attempt
                        << '/'
                        << maximumAttempts
                        << '\n';

                    if (attempt < maximumAttempts)
                    {
                        FiberPool::YieldFor(std::chrono::milliseconds(500 * attempt));
                    }
                }

                return result;
            };

        nlohmann::json items = nlohmann::json::array();

        std::unordered_set<std::string> loadedIds;

        const auto appendPage = [&items, &loadedIds](const nlohmann::json& response) -> std::optional<bool>
            {
                const auto dataIterator = response.find("data");

                if (dataIterator == response.end() || !dataIterator->is_array())
                {
                    return std::nullopt;
                }

                // EOF condition.
                if (dataIterator->empty())
                    return false;

                for (const auto& itemJson : *dataIterator)
                {
                    if (!itemJson.is_object())
                        continue;

                    std::string itemId;

                    const auto idIterator = itemJson.find("id");

                    if (idIterator != itemJson.end())
                    {
                        if (idIterator->is_string())
                        {
                            itemId = idIterator->get<std::string>();
                        }
                        else if (idIterator->is_number_integer())
                        {
                            itemId = std::to_string(idIterator->get<std::int64_t>());
                        }
                        else if (idIterator->is_number_unsigned())
                        {
                            itemId = std::to_string(idIterator->get<std::uint64_t>());
                        }
                    }

                    if (!itemId.empty() && !loadedIds.emplace(itemId).second)
                    {
                        continue;
                    }

                    items.push_back(itemJson);
                }

                return true;
            };

        // Always fetch page 1 first.
        // This prevents empty categories from launching unnecessary page requests.
        std::atomic_bool firstPageCancellation{ false };

        auto firstFetch =
            fetchPage(
                1,
                &firstPageCancellation,
                [](int){},
                [](int){});

        if (!firstFetch.Response || !firstFetch.Response->is_object())
        {
            return std::nullopt;
        }

        const auto firstResult = appendPage(*firstFetch.Response);

        if (!firstResult)
            return std::nullopt;

        if (!*firstResult)
            return items;


        // Continue paging until "data": [].
        //
        // The normal path is intentionally the same as before: launch a
        // batch at requestConcurrency and wait for it. Extra coordination is
        // used only when an empty page or HTTP 429 is actually observed.
        for (int firstPage = 2;;)
        {
            const std::size_t batchSize = currentConcurrency;

            std::vector<PageFetchResult> responses(batchSize);

            std::vector<std::shared_ptr<std::atomic_bool>> pageCancellation;

            pageCancellation.reserve(batchSize);

            for (std::size_t index = 0; index < batchSize; ++index)
            {
                pageCancellation.emplace_back(std::make_shared<std::atomic_bool>(false));
            }

            std::atomic<int> emptyPage{ noPage };
            std::atomic<int> rateLimitedPage{ noPage };

            const auto updateMinimumPage = 
                [](std::atomic<int>& target, int page)
                {
                    int observed = target.load(std::memory_order_acquire);

                    while (page < observed &&
                        !target.compare_exchange_weak(
                            observed,
                            page,
                            std::memory_order_acq_rel,
                            std::memory_order_acquire))
                    {
                    }

                    return target.load(std::memory_order_acquire);
                };

            const auto cancelPagesAfter = 
                [&](int lastPageToKeep)
                {
                    for (std::size_t index = 0; index < batchSize; ++index)
                    {
                        const int page = firstPage + static_cast<int>(index);

                        if (page > lastPageToKeep)
                        {
                            pageCancellation[index]->store(true, std::memory_order_release);
                        }
                    }
                };

            const auto cancelPagesFrom =
                [&](int firstPageToCancel)
                {
                    for (std::size_t index = 0; index < batchSize; ++index)
                    {
                        const int page = firstPage + static_cast<int>(index);

                        if (page >= firstPageToCancel)
                        {
                            pageCancellation[index]->store(true, std::memory_order_release);
                        }
                    }
                };

            const auto onEmptyPage =
                [&](int page)
                {
                    const int earliestEmptyPage = updateMinimumPage(emptyPage, page);

                    // Keep every lower page, even when it has not started
                    // yet. Only pages after the known EOF are cancelled.
                    cancelPagesAfter(earliestEmptyPage);
                };

            const auto onRateLimited =
                [&](int page)
                {
                    const int earliestRateLimitedPage = updateMinimumPage(rateLimitedPage, page);

                    // Lower pages are still useful and must finish. The
                    // rate-limited page and all higher pages are retried in
                    // the next batch at half the concurrency.
                    cancelPagesFrom(earliestRateLimitedPage);
                };

            auto group = FiberPool::CreateGroup();

            for (std::size_t index = 0; index < batchSize; ++index)
            {
                const int page = firstPage + static_cast<int>(index);

                FiberPool::Push(
                    [
                        page,
                        index,
                        &responses,
                        &pageCancellation,
                        &fetchPage,
                        &onEmptyPage,
                        &onRateLimited
                    ]
                    {
                        const auto& cancellationFlag = pageCancellation[index];

                        if (cancellationFlag->load(std::memory_order_acquire))
                        {
                            responses[index].Cancelled = true;
                            return;
                        }

                        responses[index] =
                            fetchPage(
                                page,
                                cancellationFlag.get(),
                                onEmptyPage,
                                onRateLimited);
                    },
                    group);
            }

            FiberPool::Wait(group);

            const int firstEmptyPage = emptyPage.load(std::memory_order_acquire);

            const int firstRateLimitedPage = rateLimitedPage.load(std::memory_order_acquire);

            /*
             * Process only the contiguous useful prefix. A 429 page itself
             * is retried later; an empty page is processed because it is the
             * EOF marker.
             */
            for (std::size_t index = 0; index < batchSize; ++index)
            {
                const int page = firstPage + static_cast<int>(index);

                if (firstRateLimitedPage != noPage &&
                    page >= firstRateLimitedPage &&
                    firstRateLimitedPage < firstEmptyPage)
                {
                    break;
                }

                if (firstEmptyPage != noPage && page > firstEmptyPage)
                {
                    break;
                }

                auto& response = responses[index];

                if (!response.Response || !response.Response->is_object())
                {
                    std::cout
                        << "MAG page permanently failed"
                        << " type=" << type
                        << " page=" << page
                        << '\n';

                    return std::nullopt;
                }

                const auto result = appendPage(*response.Response);

                if (!result)
                {
                    std::cout
                        << "MAG invalid page response"
                        << " type=" << type
                        << " page=" << page
                        << '\n';

                    return std::nullopt;
                }

                if (!*result)
                    return items;
            }

            if (firstRateLimitedPage != noPage && firstRateLimitedPage < firstEmptyPage)
            {
                if (currentConcurrency <= 1)
                {
                    std::cout
                        << "MAG ordered-list still rate limited at "
                        << "concurrency 1\n";

                    return std::nullopt;
                }

                const auto previousConcurrency = currentConcurrency;

                currentConcurrency = std::max<std::size_t>(1, currentConcurrency / 2);

                std::cout
                    << "MAG HTTP 429: reducing ordered-list concurrency "
                    << previousConcurrency
                    << " -> "
                    << currentConcurrency
                    << " and retrying from page "
                    << firstRateLimitedPage
                    << '\n';

                // Reauthentication was suppressed during the 429 burst. The
                // smaller retry batch may use it again if the token expired.
                m_RateLimited.store(false, std::memory_order_release);

                firstPage = firstRateLimitedPage;

                continue;
            }

            firstPage += static_cast<int>(batchSize);
        }
    }

    bool MAGApi::Handshake(bool rediscoverEndpoint)
    {
        std::vector<std::string> endpoints;

        if (!rediscoverEndpoint)
        {
            const auto session = GetSessionSnapshot();

            if (!session.Endpoint.empty())
            {
                // During token refresh, use only the endpoint that previously
                // completed authentication.
                endpoints.push_back(session.Endpoint);
            }
        }

        if (endpoints.empty())
            endpoints = BuildEndpoints();

        const auto activateHandshake =
            [&](std::string_view endpoint, const std::optional<nlohmann::json>& response)
            {
                if (!response || !response->is_object())
                    return false;

                std::cout << "MAG handshake response: " << response->dump(4) << '\n';

                const auto token = response->value("token", std::string{});

                if (token.empty())
                    return false;

                auto random = response->value("random", std::string{});

                if (random.empty())
                {
                    random = GenerateRandom();
                }
                else
                {
                    std::transform(
                        random.begin(),
                        random.end(),
                        random.begin(),
                        [](unsigned char character)
                        {
                            return static_cast<char>(std::tolower(character));
                        });
                }

                {
                    std::scoped_lock stateLock(m_StateMutex);
                    m_Endpoint = std::string(endpoint);
                    m_Token = token;
                    m_Random = std::move(random);
                }

                std::cout
                    << "MAG handshake endpoint: "
                    << endpoint
                    << '\n';

                return true;
            };

        for (const auto& endpoint : endpoints)
        {
            // Do not carry cookies returned by a failed endpoint candidate
            // into the next candidate.
            const auto cookiesBeforeEndpoint = m_Http.Cookies();

            long statusCode = 0;

            HttpParameters parameters;
            parameters.Add("token", "");

            auto response = Request(
                endpoint,
                "stb",
                "handshake",
                parameters,
                &statusCode,
                false);

            if (activateHandshake(endpoint, response))
                return true;

            if (statusCode == 429)
            {
                m_Http.SetCookies(cookiesBeforeEndpoint);
                return false;
            }

            if (statusCode != 404 || !endpoint.ends_with("/server/load.php"))
            {
                m_Http.SetCookies(cookiesBeforeEndpoint);
                continue;
            }

            const auto generatedToken = GenerateToken();
            const auto prehash = Hash::Sha1(generatedToken);

            if (generatedToken.empty() || prehash.empty())
            {
                m_Http.SetCookies(cookiesBeforeEndpoint);
                continue;
            }

            HttpParameters retryParameters;
            retryParameters.Add("token", generatedToken);
            retryParameters.Add("prehash", prehash);

            std::cout
                << "Retrying MAG handshake"
                << " with token and prehash at "
                << endpoint
                << '\n';

            response = Request(
                endpoint,
                "stb",
                "handshake",
                retryParameters,
                &statusCode,
                false);

            if (activateHandshake(endpoint, response))
                return true;

            if (statusCode == 429)
            {
                m_Http.SetCookies(cookiesBeforeEndpoint);
                return false;
            }

            m_Http.SetCookies(cookiesBeforeEndpoint);
        }

        return false;
    }

    bool MAGApi::GetProfile()
    {
        auto session = GetSessionSnapshot();

        if (session.Endpoint.empty() || session.Token.empty())
            return false;

        const auto& mac = m_Profile.MacAddress;

        std::string serial = m_Profile.SerialNumber;

        if (serial.empty())
        {
            const auto md5 = Hash::Md5(mac, true);

            if (md5.size() >= 13)
                serial = md5.substr(0, 13);
        }

        std::string deviceId = m_Profile.DeviceId;

        if (deviceId.empty())
            deviceId = Hash::Sha256(mac, true);

        std::string deviceId2 = m_Profile.DeviceId2;

        if (deviceId2.empty())
            deviceId2 = deviceId;

        std::string signature = m_Profile.Signature;

        if (signature.empty())
            signature = Hash::Sha256(mac + serial + deviceId + deviceId2, true);

        if (session.Random.empty())
            session.Random = GenerateRandom();

        const nlohmann::ordered_json metrics = {
            { "mac", mac },
            { "sn", serial },
            { "type", "STB" },
            { "model", "MAG250" },
            { "uid", "" },
            { "random", session.Random }
        };

        HttpParameters parameters;

        parameters.Add("hd", "1");

        parameters.Add(
            "ver",
            "ImageDescription: 0.2.18-r23-250; "
            "ImageDate: Thu Sep 13 11:31:16 EEST 2018; "
            "PORTAL version: 5.6.2; "
            "API Version: JS API version: 343; "
            "STB API version: 146; "
            "Player Engine version: 0x58c");

        parameters.Add("num_banks", "2");
        parameters.Add("sn", serial);
        parameters.Add("stb_type", "MAG250");
        parameters.Add("client_type", "STB");
        parameters.Add("image_version", "218");
        parameters.Add("video_out", "hdmi");
        parameters.Add("device_id", deviceId);
        parameters.Add("device_id2", deviceId2);
        parameters.Add("signature", signature);
        parameters.Add("auth_second_step", "1");
        parameters.Add("hw_version", "1.7-BD-00");
        parameters.Add("not_valid_token", "0");
        parameters.Add("metrics", metrics.dump());
        parameters.Add("hw_version_2", Hash::Sha1(mac));
        parameters.Add("timestamp", std::to_string(std::time(nullptr)));
        parameters.Add("api_signature", "262");
        parameters.Add("prehash", "");

        const auto response = Request(
            session.Endpoint,
            "stb",
            "get_profile",
            parameters,
            nullptr);

        if (!response || !response->is_object())
            return false;

        auto profileInfo = *response;

		//std::cout << "MAG profile info: " << profileInfo.dump(4) << '\n';
        const auto refreshedToken = profileInfo.value("token", std::string{});

        {
            std::scoped_lock stateLock(m_StateMutex);
            m_ProfileInfo = std::move(profileInfo);
            m_Random = std::move(session.Random);

            if (!refreshedToken.empty())
                m_Token = refreshedToken;
        }

        return true;
    }

    std::string MAGApi::BuildPortalBase() const
    {
        std::string portal = m_Profile.Portal;

        while (!portal.empty() && portal.back() == '/')
        {
            portal.pop_back();
        }

        if (portal.ends_with("/portal.php"))
        {
            portal.resize(portal.size() - std::string_view("/portal.php").size());
        }
        else if (portal.ends_with("/server/load.php"))
        {
            portal.resize(portal.size() - std::string_view("/server/load.php").size());
        }

        while (!portal.empty() && portal.back() == '/')
        {
            portal.pop_back();
        }

        if (portal.ends_with("/c"))
        {
            portal.resize(portal.size() - 2);
        }

        return portal;
    }

    std::string MAGApi::BuildReferer(std::string_view endpoint)
    {
        std::string portal(endpoint);

        while (!portal.empty() &&
            portal.back() == '/')
        {
            portal.pop_back();
        }

        if (portal.ends_with("/portal.php"))
        {
            portal.resize(portal.size() - std::string_view("/portal.php").size());
        }
        else if (portal.ends_with("/server/load.php"))
        {
            portal.resize(portal.size() - std::string_view("/server/load.php").size());
        }

        while (!portal.empty() && portal.back() == '/')
        {
            portal.pop_back();
        }

        return portal + "/c/index.html";
    }

    std::vector<std::string> MAGApi::BuildEndpoints() const
    {
        std::vector<std::string> endpoints;

        const auto addEndpoint =
            [&](std::string endpoint)
            {
                if (endpoint.empty())
                    return;

                if (std::find(
                    endpoints.begin(),
                    endpoints.end(),
                    endpoint) ==
                    endpoints.end())
                {
                    endpoints.emplace_back(std::move(endpoint));
                }
            };

        std::string portal = m_Profile.Portal;

        while (!portal.empty() && portal.back() == '/')
        {
            portal.pop_back();
        }

        /*
         * Respect an exact endpoint supplied by
         * the user before probing alternatives.
         */
        if (portal.ends_with("/portal.php") || portal.ends_with("/server/load.php"))
        {
            addEndpoint(portal);
        }

        const auto base = BuildPortalBase();

        addEndpoint(base + "/portal.php");
        addEndpoint(base + "/server/load.php");

        if (!base.ends_with("/stalker_portal"))
        {
            addEndpoint(base + "/stalker_portal/server/load.php");
        }

        return endpoints;
    }

    bool MAGApi::WaitForRequestSlot()
    {
        using clock = std::chrono::steady_clock;

        for (;;)
        {
            clock::time_point wakeTime;

            {
                std::scoped_lock lock(m_RequestRateMutex);

                const auto now = clock::now();

                // We may start a request now.
                if (now >= m_NextRequestTime)
                {
                    m_NextRequestTime = now + m_RequestInterval;

                    return true;
                }

                wakeTime = m_NextRequestTime;
            }

            // Cooperative wait. Other FiberPool jobs can continue.
            const auto now = clock::now();

            if (wakeTime > now)
            {
                FiberPool::YieldFor(wakeTime - now);
            }
        }
    }


    std::optional<nlohmann::json> MAGApi::Request(
        std::string_view endpoint,
        std::string_view type,
        std::string_view action,
        const HttpParameters& parameters,
        long* statusCode,
        bool includeTokenCookie,
        bool allowReauthenticate,
        const std::atomic_bool* requestCancellationFlag)
    {
        /*
         * Keep only a small portal-wide spacing between
         * requests. Retry-After is intentionally ignored;
         * failures are bounded by the caller's retry count.
         */
        if (requestCancellationFlag && requestCancellationFlag->load(std::memory_order_acquire))
        {
            return std::nullopt;
        }

        if (!WaitForRequestSlot())
            return std::nullopt;

        if (requestCancellationFlag && requestCancellationFlag->load(std::memory_order_acquire))
        {
            return std::nullopt;
        }

        /*
         * Take the authentication snapshot AFTER
         * waiting.
         *
         * Another fiber may have refreshed the
         * token while this request was waiting for
         * its request slot.
         */
        const auto session = GetSessionSnapshot();

        HttpRequest request;

        request.Method = HttpMethod::Get;

        request.Url = std::string(endpoint);

        request.ForceIpv4 = true;
        request.RetryIpv4Addresses = true;
        request.Timeout = 60L;
        request.ConnectTimeout = 15L;
        request.AddressConnectTimeoutMs = 5000L;
        request.LowSpeedLimit = 1L;
        request.LowSpeedTime = 15L;
        request.CancellationFlag = requestCancellationFlag;

        if (action == "handshake")
        {
            request.Timeout = 120L;
            request.ConnectTimeout = 60L;
            request.LowSpeedLimit = 1L;
            request.LowSpeedTime = 30L;
        }

        if (action == "get_ordered_list")
        {
            request.Timeout = 30L;
            request.ConnectTimeout = 5L;
            request.AddressConnectTimeoutMs = 2000L;
            request.LowSpeedLimit = 1L;
            request.LowSpeedTime = 15L;
        }

        request.Headers.Set("Referer", BuildReferer(endpoint));

        /*
         * Bearer token.
         */
        if (action != "handshake" && !session.Token.empty())
        {
            request.Headers.Set("Authorization", std::format("Bearer {}", session.Token));
        }

        request.Parameters.Add("type", std::string(type));
        request.Parameters.Add("action", std::string(action));

        for (const auto& [name, value] : parameters)
        {
            request.Parameters.Add(name, value);
        }

        request.Parameters.Add("JsHttpRequest", "1-xml");

        /*
         * MAG token cookie.
         */
        if (includeTokenCookie && !session.Token.empty())
        {
            request.Cookies.Set("token", session.Token);
        }

        const auto response = m_Http.Send(request);

        if (statusCode)
        {
            *statusCode = response.StatusCode;
        }

        if (response.StatusCode == 429)
        {
            // Do not honor Retry-After as a persistent local cooldown. For
            // ordered-list pagination, GetOrderedList() will halve the
            // concurrency and retry from the first 429 page. The flag only
            // suppresses duplicate reauthentication during this burst.
            if (action == "get_ordered_list")
            {
                m_RateLimited.store(true, std::memory_order_release);
            }

            std::cout
                << "MAG HTTP 429\n";

            return std::nullopt;
        }

        const bool authorizationFailed = response.Body.find("Authorization failed") != std::string::npos;

        if (authorizationFailed &&
            allowReauthenticate &&
            action != "handshake" &&
            action != "get_profile")
        {
            const std::string retryType(type);
            const std::string retryAction(action);

            std::cout
                << "MAG authorization expired. "
                << "Refreshing authentication...\n";

            /*
             * Generation-aware refresh prevents
             * every waiting request from performing
             * its own handshake.
             */
            if (!Reauthenticate(session.Generation))
            {
                std::cout
                    << "MAG reauthentication failed\n";

                return std::nullopt;
            }

            const auto refreshedSession = GetSessionSnapshot();

            if (refreshedSession.Endpoint.empty())
                return std::nullopt;

            std::cout
                << "MAG authentication refreshed. "
                << "Retrying request...\n";

            return Request(
                refreshedSession.Endpoint,
                retryType,
                retryAction,
                parameters,
                statusCode,
                includeTokenCookie,
                false,
                requestCancellationFlag);
        }

        /*
         * Some MAG portals return useful JSON even
         * with an unusual HTTP status, so parse JSON
         * before generic HTTP failure handling.
         */
        auto root = nlohmann::json::parse(response.Body, nullptr, false);

        if (!root.is_discarded() && root.is_object())
        {
            const auto jsIt = root.find("js");

            if (jsIt != root.end())
            {
                if (!response.Success())
                {
                    std::cout
                        << "MAG request returned usable JSON"
                        << " with HTTP status "
                        << response.StatusCode
                        << '\n';
                }

                return *jsIt;
            }
        }

        if (!response.Success())
        {
            std::cout
                << "MAG request failed\n"
                << "Endpoint: "
                << endpoint
                << '\n'
                << "Type: "
                << type
                << '\n'
                << "Action: "
                << action
                << '\n'
                << "HTTP status: "
                << response.StatusCode
                << '\n'
                << "CURL code: "
                << response.TransportCode
                << '\n'
                << "CURL error: "
                << response.TransportError
                << '\n'
                << "Effective URL: "
                << response.EffectiveUrl
                << '\n'
                << "DNS time: "
                << response.NameLookupTime
                << " seconds\n"
                << "Connect time: "
                << response.ConnectTime
                << " seconds\n"
                << "First byte time: "
                << response.StartTransferTime
                << " seconds\n"
                << "Total time: "
                << response.TotalTime
                << " seconds\n"
                << "Body: "
                << response.Body
                << '\n';

            return std::nullopt;
        }

        if (root.is_discarded() || !root.is_object())
        {
            std::cout
                << "Invalid MAG JSON\n"
                << "Endpoint: "
                << endpoint
                << '\n'
                << "Body: "
                << response.Body
                << '\n';

            return std::nullopt;
        }

        const auto jsIt = root.find("js");

        if (jsIt == root.end())
        {
            std::cout
                << "MAG response has no js field\n"
                << root.dump(4)
                << '\n';

            return std::nullopt;
        }

        return *jsIt;
    }

    // test
    std::string MAGApi::CreateVodFileLink(std::string_view movieId)
    {
        const auto files = GetVodFiles(movieId);

        if (!files || !files->is_array())
        {
            return {};
        }

        for (const auto& file : *files)
        {
            if (!file.is_object())
                continue;

            std::string fileId;

            if (const auto iterator = file.find("id"); iterator != file.end())
            {
                if (iterator->is_string())
                {
                    fileId = iterator->get<std::string>();
                }
                else if (iterator->is_number_integer())
                {
                    fileId = std::to_string(iterator->get<std::int64_t>());
                }
                else if (iterator->is_number_unsigned())
                {
                    fileId = std::to_string(iterator->get<std::uint64_t>());
                }
            }

            /*
             * Prefer middleware resolution using the file ID.
             */
            if (!fileId.empty())
            {
                const auto fileCommand = std::format("/media/file_{}.mpg", fileId);

                auto link = CreateLink("vod", fileCommand);

                if (!link.empty())
                    return link;
            }

            /*
             * Direct URL fallback.
             */
            std::string command = file.value("cmd", std::string{});

            if (command.empty())
            {
                command = file.value("url", std::string{});
            }

            if (!command.empty())
            {
                auto link = CreateLink("vod", command);

                if (!link.empty())
                    return link;
            }
        }

        return {};
    }

    std::string MAGApi::CreateVodEpisodeLink(std::string_view videoId, std::string_view seasonId, std::string_view episodeId)
    {
        const auto files = GetVodEpisodeFiles(videoId, seasonId, episodeId);

        if (!files || !files->is_array())
        {
            return {};
        }

        for (const auto& file : *files)
        {
            if (!file.is_object())
                continue;

            bool isFile = false;

            if (const auto iterator = file.find("is_file"); iterator != file.end())
            {
                if (iterator->is_boolean())
                {
                    isFile = iterator->get<bool>();
                }
                else if (iterator->is_string())
                {
                    const auto value = iterator->get<std::string>();

                    isFile = value == "1" || value == "true" || value == "True";
                }
                else if (iterator->is_number_integer())
                {
                    isFile = iterator->get<std::int64_t>() != 0;
                }
            }

            /*
             * First use the actual VOD file ID.
             *
             * Some portals return an internal storage URL in
             * cmd/url that cannot be opened directly and gives
             * HTTP 403.
             */
            if (isFile)
            {
                std::string fileId;

                if (const auto iterator = file.find("id"); iterator != file.end())
                {
                    if (iterator->is_string())
                    {
                        fileId = iterator->get<std::string>();
                    }
                    else if (iterator->is_number_integer())
                    {
                        fileId = std::to_string(iterator->get<std::int64_t>());
                    }
                    else if (iterator->is_number_unsigned())
                    {
                        fileId = std::to_string(iterator->get<std::uint64_t>());
                    }
                }

                if (!fileId.empty())
                {
                    const auto fileCommand = std::format("/media/file_{}.mpg", fileId);

                    auto link = CreateLink("vod", fileCommand);

                    if (!link.empty())
                    {
                        std::cout
                            << "MAG VOD episode resolved using "
                            "file ID: "
                            << fileId
                            << '\n';

                        return link;
                    }
                }
            }

            /*
             * Compatibility fallback for portals where the
             * returned cmd/url really is directly playable.
             */
            std::string command = file.value("cmd", std::string{});

            if (command.empty())
            {
                command = file.value("url", std::string{});
            }

            if (!command.empty())
            {
                auto link = CreateLink("vod", command);

                if (!link.empty())
                    return link;
            }
        }

        return {};
    }
}
