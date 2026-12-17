#pragma once
#include "../../network/HttpSession.hpp"
#include <nlohmann/json.hpp>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include <chrono>
#include <atomic>

namespace MeowTV
{
    class MAGProfile;

    class MAGApi
    {
    public:
        explicit MAGApi(const MAGProfile& profile);

        bool Authenticate(bool rediscoverEndpoint = true);

        std::optional<nlohmann::json> GetLiveCategories();
        std::optional<nlohmann::json> GetLiveChannels(std::string_view categoryId);
        std::optional<nlohmann::json> GetAllLiveChannels();

        std::optional<nlohmann::json> GetEPGInfo();
        std::optional<nlohmann::json> GetShortEPG(std::string_view channelId);

        std::optional<nlohmann::json> GetVodCategories();
        std::optional<nlohmann::json> GetVodItems(std::string_view categoryId);
        std::optional<nlohmann::json> SearchVodItem(std::string_view query);

        std::optional<nlohmann::json> GetSeriesCategories();
        std::optional<nlohmann::json> GetSeriesItems(std::string_view categoryId);
        std::optional<nlohmann::json> SearchSeriesItem(std::string_view query);

        std::optional<nlohmann::json> GetSeasons(std::string_view seriesId);
        std::optional<nlohmann::json> GetEpisodes(std::string_view seriesId, std::string_view seasonId);

        std::optional<nlohmann::json> GetVodFiles(std::string_view movieId);

        std::optional<nlohmann::json> GetVodSeasons(std::string_view movieId);
        std::optional<nlohmann::json> GetVodEpisodes(std::string_view movieId, std::string_view seasonId);

        std::optional<nlohmann::json> GetVodEpisodeFiles(std::string_view videoId, std::string_view seasonId, std::string_view episodeId);
                
        std::string CreateLink(std::string_view type, std::string_view command, std::string_view series = {});
        std::string CreateVodFileLink(std::string_view movieId);
        std::string CreateVodEpisodeLink(std::string_view videoId, std::string_view seasonId, std::string_view episodeId);

        const nlohmann::json& ProfileInfo() const;        

    private:
        struct SessionSnapshot
        {
            std::string Endpoint;
            std::string Token;
            std::string Random;
            std::uint64_t Generation = 0;
        };

        bool AuthenticateImpl(bool rediscoverEndpoint);
        bool Reauthenticate(std::uint64_t failedGeneration);

        bool Handshake(bool rediscoverEndpoint);
        bool GetProfile();

        SessionSnapshot GetSessionSnapshot() const;

        std::optional<nlohmann::json>
            GetOrderedList(
                std::string_view type,
                const HttpParameters& parameters,
                std::size_t requestConcurrency = 32);

        std::optional<nlohmann::json>
            Request(
                std::string_view endpoint,
                std::string_view type,
                std::string_view action,
                const HttpParameters& parameters = {},
                long* statusCode = nullptr,
                bool includeTokenCookie = true,
                bool allowReauthenticate = true,
                const std::atomic_bool* requestCancellationFlag = nullptr);

        std::vector<std::string> BuildEndpoints() const;

        std::string BuildPortalBase() const;
        static std::string BuildReferer(std::string_view endpoint);
        static std::string GenerateToken();
        static std::string GenerateRandom();

    private:
        bool WaitForRequestSlot();

    private:
        const MAGProfile& m_Profile;
        HttpSession m_Http;

        mutable std::mutex m_StateMutex;
        std::mutex m_AuthenticationMutex;

        std::string m_Endpoint;
        std::string m_Token;
        std::string m_Random;
        std::uint64_t m_AuthenticationGeneration = 0;

        nlohmann::json m_ProfileInfo;

        mutable std::mutex m_RequestRateMutex;
        std::chrono::steady_clock::time_point m_NextRequestTime{};
        std::chrono::milliseconds m_RequestInterval{ 250 };

        // Used only while an ordered-list batch is handling HTTP 429 to
        // suppress duplicate reauthentication. No Retry-After cooldown is stored.
        std::atomic_bool m_RateLimited{ false };
    };
}