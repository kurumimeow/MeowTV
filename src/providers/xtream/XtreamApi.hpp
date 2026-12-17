#pragma once
#include "../../network/HttpSession.hpp"
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>

namespace MeowTV
{
    class XtreamProfile;

    class XtreamApi
    {
    public:
        explicit XtreamApi(const XtreamProfile& profile);

        std::optional<nlohmann::json> GetLiveCategories() const;
        std::optional<nlohmann::json> GetLiveStreams(std::string_view categoryId = {}) const;

        std::optional<nlohmann::json> GetVodCategories() const;
        std::optional<nlohmann::json> GetVodStreams(std::string_view categoryId = {}) const;
        std::optional<nlohmann::json> GetVodInfo(std::string_view vodId) const;

        std::optional<nlohmann::json> GetSeriesCategories() const;
        std::optional<nlohmann::json> GetSeries(std::string_view categoryId = {}) const;
        std::optional<nlohmann::json> GetSeriesInfo(std::string_view seriesId) const;

        std::optional<std::string> GetXMLTV() const;
        std::optional<nlohmann::json> GetSimpleDataTable(std::string_view streamId) const;

    private:
        std::optional<nlohmann::json> Request(std::string_view action, const HttpParameters& parameters = {}) const;
        std::optional<std::string> RequestEndpoint(
            std::string_view endpoint,
            std::string_view action,
            const HttpParameters& parameters = {}) const;

    private:
        const XtreamProfile& m_Profile;
        mutable HttpSession m_Http;
    };
}