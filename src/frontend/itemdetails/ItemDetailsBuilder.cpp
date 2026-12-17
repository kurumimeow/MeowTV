#include "ItemDetailsBuilder.hpp"
#include "../../browser/BrowserNode.hpp"
#include "../../app/Application.hpp"
#include "../../media/Media.hpp"
#include "../../media/Folder.hpp"
#include "../../profiles/Profile.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cstdio>
#include <string>
#include <utility>

namespace
{
    using Json = nlohmann::json;

    std::string FormatDuration(long long totalSeconds)
    {
        if (totalSeconds <= 0) return {};
        std::string value;
        const long long hours = totalSeconds / 3600;
        const long long minutes = (totalSeconds % 3600) / 60;
        const long long seconds = totalSeconds % 60;
        const auto append = [&value](long long amount, const char* unit)
        {
            if (amount <= 0) return;
            if (!value.empty()) value += ' ';
            value += std::to_string(amount);
            value += unit;
        };
        append(hours, "h"); append(minutes, "m"); append(seconds, "s");
        return value;
    }
}

namespace MeowTV::Views
{
    ItemDetailsBuilder::ItemDetailsBuilder(Application& app) : m_App(app) {}

    bool ItemDetailsBuilder::Build(const std::shared_ptr<LibraryItem>& item, ItemDetails& details)
    {
        details = {};
        if (!item || !item->ProviderData)
            return false;

        const auto* profile = m_App.ProfileSelection().Activated();
        if (!profile)
            return false;

        m_Details = &details;
        bool hasDetails = false;
        switch (item->ItemType())
        {
        case LibraryItemType::Media:
        {
            const auto media = std::static_pointer_cast<Media>(item);

            switch (profile->Type())
            {
            case ProviderType::M3U:
                switch (media->Type)
                {
                case MediaType::Live:
                    hasDetails = DrawM3ULive(item);
                    break;
                }
                break;
            case ProviderType::Xtream:
                switch (media->Type)
                {
                case MediaType::Live:
                    hasDetails = DrawXtreamLive(item);
                    break;
                case MediaType::Movie:
                    hasDetails = DrawXtreamMovie(item);
                    break;
                case MediaType::Episode:
                    hasDetails = DrawXtreamEpisode(item);
                    break;
                }
                break;
            case ProviderType::MAG:
                switch (media->Type)
                {
                case MediaType::Live:
                    hasDetails = DrawMAGLive(item);
                    break;
                case MediaType::Movie:
                    hasDetails = DrawMAGMovie(item);
                    break;
                case MediaType::Episode:
                    hasDetails = DrawMAGEpisode(item);
                    break;
                case MediaType::VodEpisode:
                    hasDetails = DrawMAGVodEpisode(item);
                    break;
                }
                break;            
            default:
                break;
            }
            break;
        }
        case LibraryItemType::Folder:
        {
            const auto folder = std::static_pointer_cast<Folder>(item);

            switch (profile->Type())
            {
            case ProviderType::Xtream:
                switch (folder->Type)
                {
                case FolderType::Series:
                    hasDetails = DrawXtreamSeries(item);
                    break;
                case FolderType::Season:
                    hasDetails = DrawXtreamSeason(item);
                    break;
                }
                break;
            case ProviderType::MAG:
                switch (folder->Type)
                {
                case FolderType::Series:
                    hasDetails = DrawMAGSeries(item);
                    break;
                case FolderType::Season:
                    hasDetails = DrawMAGSeason(item);
                    break;
                case FolderType::VodSeries:
                    hasDetails = DrawMAGVodSeries(item);
                    break;
                case FolderType::VodSeason:
                    hasDetails = DrawMAGVodSeason(item);
                    break;
                }
                break;
            case ProviderType::M3U:
            default:
                break;
            }
            break;
        }
        default:
            break;
        }
        m_Details = nullptr;
        return hasDetails;
    }

    bool ItemDetailsBuilder::DrawM3ULive(const std::shared_ptr<LibraryItem>& item)
    {
        const auto& providerData = *item->ProviderData;
        auto& details = *m_Details;

        details.poster_url = providerData.Value<std::string>("tvg-logo", item->Logo);
        details.name = providerData.Value<std::string>("name", item->Name);

        return true;
    }

    bool ItemDetailsBuilder::DrawXtreamLive(const std::shared_ptr<LibraryItem>& item)
    {
        const auto& providerData = *item->ProviderData;
        auto& details = *m_Details;

        details.poster_url = providerData.Value<std::string>("stream_icon", item->Logo);
        details.name = providerData.Value<std::string>("name", item->Name);

		return true;
    }

    bool ItemDetailsBuilder::DrawXtreamMovie(const std::shared_ptr<LibraryItem>& item)
    {
        const auto& providerData = *item->ProviderData;
        const Json& json = providerData.Json();
        const Json* info = nullptr;
        const Json* movieData = nullptr;

        if (json.is_object())
        {
            const auto extendedIt = json.find("extended_info");
            if (extendedIt != json.end() && extendedIt->is_object())
            {
                const auto infoIt = extendedIt->find("info");
                if (infoIt != extendedIt->end() && infoIt->is_object())
                    info = &*infoIt;

                const auto movieDataIt = extendedIt->find("movie_data");
                if (movieDataIt != extendedIt->end() && movieDataIt->is_object())
                    movieData = &*movieDataIt;
            }
        }

        const Json emptyObject = Json::object();
        const Json& infoJson = info ? *info : emptyObject;
        const Json& movieDataJson = movieData ? *movieData : emptyObject;
        auto& details = *m_Details;

        details.poster_url = providerData.Value<std::string>(infoJson, "cover_big", {});
        if (details.poster_url.empty())
            details.poster_url = providerData.Value<std::string>(infoJson, "movie_image", {});
        if (details.poster_url.empty())
            details.poster_url = providerData.Value<std::string>("stream_icon", item->Logo);

        // Title priority: info.name, info.o_name, movie_data.title,
        // movie_data.name, root.title, root.name.
        details.name = providerData.Value<std::string>(infoJson, "name", {});
        if (details.name.empty())
            details.name = providerData.Value<std::string>(infoJson, "o_name", {});
        if (details.name.empty())
            details.name = providerData.Value<std::string>(movieDataJson, "title", {});
        if (details.name.empty())
            details.name = providerData.Value<std::string>(movieDataJson, "name", {});
        if (details.name.empty())
            details.name = providerData.Value<std::string>("title", {});
        if (details.name.empty())
            details.name = providerData.Value<std::string>("name", item->Name);

        // Year priority: root.year, movie_data.year, root.release_date,
        // info.release_date, info.releasedate.
        details.year = providerData.Value<std::string>("year", {});
        if (details.year.empty())
            details.year = providerData.Value<std::string>(movieDataJson, "year", {});
        if (details.year.empty())
            details.year = providerData.Value<std::string>("release_date", {});
        if (details.year.empty())
            details.year = providerData.Value<std::string>(infoJson, "release_date", {});
        if (details.year.empty())
            details.year = providerData.Value<std::string>(infoJson, "releasedate", {});
        if (details.year.size() >= 4)
            details.year.resize(4);

        // Prefer the supplied HH:MM:SS duration, then duration_secs,
        // and finally episode_run_time in minutes.
        const std::string durationText = providerData.Value<std::string>(infoJson, "duration", {});
        if (!durationText.empty())
        {
            long long hours = 0;
            long long minutes = 0;
            long long seconds = 0;
            if (std::sscanf(
                durationText.c_str(), "%lld:%lld:%lld",
                &hours, &minutes, &seconds) == 3 &&
                hours >= 0 && minutes >= 0 && minutes < 60 &&
                seconds >= 0 && seconds < 60)
            {
                details.duration = FormatDuration(hours * 3600 + minutes * 60 + seconds);
            }
        }

        if (details.duration.empty())
        {
            const std::string secondsText = providerData.Value<std::string>(infoJson, "duration_secs", {});
            try
            {
                details.duration = FormatDuration(std::stoll(secondsText));
            }
            catch (...)
            {
                // Missing or malformed duration_secs; try episode_run_time.
            }
        }
        if (details.duration.empty())
        {
            const std::string runTimeText = providerData.Value<std::string>(infoJson, "episode_run_time", {});
            try
            {
                const long long minutes = std::stoll(runTimeText);
                if (minutes > 0)
                    details.duration = FormatDuration(minutes * 60);
            }
            catch (...)
            {
                // Ignore an absent or malformed run time.
            }
        }

        details.rating = providerData.Value<std::string>(infoJson, "rating", {});
        if (details.rating.empty())
            details.rating = providerData.Value<std::string>("rating", {});

        details.age_rating = providerData.Value<std::string>(infoJson, "mpaa_rating", {});
        if (details.age_rating.empty())
            details.age_rating = providerData.Value<std::string>(infoJson, "age", {});
        // Description priority: root.plot, info.description, info.plot.
        details.description = providerData.Value<std::string>("plot", {});
        if (details.description.empty())
            details.description = providerData.Value<std::string>(infoJson, "description", {});
        if (details.description.empty())
            details.description = providerData.Value<std::string>(infoJson, "plot", {});
        if (details.description.empty())
            details.description = item->Description;

        details.genre = providerData.Value<std::string>("genre", {});
        if (details.genre.empty())
            details.genre = providerData.Value<std::string>(infoJson, "genre", {});

        details.release_date = providerData.Value<std::string>("release_date", {});
        if (details.release_date.empty())
            details.release_date = providerData.Value<std::string>(infoJson, "release_date", {});
        if (details.release_date.empty())
            details.release_date = providerData.Value<std::string>(infoJson, "releasedate", {});

        details.actor = providerData.Value<std::string>("cast", {});
        if (details.actor.empty())
            details.actor = providerData.Value<std::string>(infoJson, "cast", {});
        if (details.actor.empty())
            details.actor = providerData.Value<std::string>(infoJson, "actors", {});

        details.director = providerData.Value<std::string>("director", {});
        if (details.director.empty())
            details.director = providerData.Value<std::string>(infoJson, "director", {});

        return true;
    }

    bool ItemDetailsBuilder::DrawXtreamSeries(const std::shared_ptr<LibraryItem>& item)
    {
        const auto& providerData = *item->ProviderData;
        auto& details = *m_Details;

        details.poster_url = providerData.Value<std::string>("cover", {});
        details.name = providerData.Value<std::string>("name", item->Name);

        // Xtream series releaseDate is YYYY-MM-DD; retain the full date and
        // derive the year for the metadata line.
        details.release_date = providerData.Value<std::string>("releaseDate", {});
        if (details.release_date.size() >= 4)
            details.year = details.release_date.substr(0, 4);

        // episode_run_time is supplied in minutes.
        try
        {
            const long long minutes = std::stoll(providerData.Value<std::string>("episode_run_time", {}));
            if (minutes > 0)
                details.duration = FormatDuration(minutes * 60);
        }
        catch (...) {}

        details.rating = providerData.Value<std::string>("rating", {});
        details.description = providerData.Value<std::string>("plot", {});
        details.genre = providerData.Value<std::string>("genre", {});
        details.actor = providerData.Value<std::string>("cast", {});
        details.director = providerData.Value<std::string>("director", {});

        return true;
    }

    bool ItemDetailsBuilder::DrawXtreamSeason(const std::shared_ptr<LibraryItem>& item)
    {
        auto& workspace = m_App.GetWorkspace();
        BrowserNode* seasonNode = workspace.Tree().FindNode(item->Id);
        if (!seasonNode)
            seasonNode = workspace.Search().Tree().FindNode(item->Id);

        // A season fills the missing details from its containing series.
        std::shared_ptr<LibraryItem> series;
        if (seasonNode && seasonNode->Parent)
        {
            const auto& parentItem = seasonNode->Parent->Item;
            if (parentItem && parentItem->ItemType() == LibraryItemType::Folder)
            {
                const auto folder = std::static_pointer_cast<Folder>(parentItem);
                if (folder->Type == FolderType::Series)
                {
                    series = parentItem;
                }
            }
        }

        if (!series || !series->ProviderData || !DrawXtreamSeries(series))
            return false;

        const auto& providerData = *item->ProviderData;
        auto& details = *m_Details;

        std::string poster_url = providerData.Value<std::string>("cover", {});
        if (poster_url.empty())
            poster_url = providerData.Value<std::string>("cover_big", {});
        if (!poster_url.empty())
            details.poster_url = poster_url;

        if (details.name.empty())
            details.name = providerData.Value<std::string>("name", item->Name);
        else
            details.name += " | " + providerData.Value<std::string>("name", item->Name);

        std::string release_date = providerData.Value<std::string>("air_date", {});
        if (!release_date.empty())
            details.release_date = release_date;

        if (details.release_date.size() >= 4)
            details.year = details.release_date.substr(0, 4);

        std::string rating = providerData.Value<std::string>("vote_average", {});
        if (!rating.empty())
            details.rating = rating;

        details.episode_count = providerData.Value<std::string>("episode_count", {});

        std::string description = providerData.Value<std::string>("overview", {});
        if (!description.empty())
            details.description = description;

        details.duration.clear();

        return true;
    }

    bool ItemDetailsBuilder::DrawXtreamEpisode(const std::shared_ptr<LibraryItem>& item)
    {
        auto& workspace = m_App.GetWorkspace();
        BrowserNode* episodeNode = workspace.Tree().FindNode(item->Id);
        if (!episodeNode)
            episodeNode = workspace.Search().Tree().FindNode(item->Id);

        // An episode fills the missing details from its containing season.
        std::shared_ptr<LibraryItem> season;
        if (episodeNode && episodeNode->Parent)
        {
            const auto& parentItem = episodeNode->Parent->Item;
            if (parentItem && parentItem->ItemType() == LibraryItemType::Folder)
            {
                const auto folder = std::static_pointer_cast<Folder>(parentItem);
                if (folder->Type == FolderType::Season)
                {
                    season = parentItem;
                }
            }
        }

        if (!season || !season->ProviderData || !DrawXtreamSeason(season))
            return false;

        const auto& providerData = *item->ProviderData;
        const Json& json = providerData.Json();

        const Json emptyObject = Json::object();
        const Json* info = nullptr;
        if (json.is_object())
        {
            const auto infoIt = json.find("info");
            if (infoIt != json.end() && infoIt->is_object())
                info = &*infoIt;
        }
        const Json& infoJson = info ? *info : emptyObject;
        auto& details = *m_Details;

        std::string poster_url = providerData.Value<std::string>(infoJson, "movie_image", item->Logo);
        if (!poster_url.empty())
            details.poster_url = poster_url;

        if (details.name.empty())
            details.name = providerData.Value<std::string>("title", item->Name);
        else
            details.name += " | " + providerData.Value<std::string>("title", item->Name);

        std::string release_date = providerData.Value<std::string>(infoJson, "releasedate", {});
        if (release_date.empty())
            release_date = providerData.Value<std::string>(infoJson, "release_date", {});
        if (!release_date.empty())
            details.release_date = release_date;

        if (details.release_date.size() >= 4)
            details.year = details.release_date.substr(0, 4);

        // Prefer the provider's HH:MM:SS duration, then duration_secs.
        const std::string durationText = providerData.Value<std::string>(infoJson, "duration", {});
        if (!durationText.empty() && durationText != "0")
        {
            long long hours = 0;
            long long minutes = 0;
            long long seconds = 0;
            if (std::sscanf(
                durationText.c_str(), "%lld:%lld:%lld",
                &hours, &minutes, &seconds) == 3 &&
                hours >= 0 && minutes >= 0 && minutes < 60 &&
                seconds >= 0 && seconds < 60)
            {
                details.duration = FormatDuration(hours * 3600 + minutes * 60 + seconds);
            }
        }
        if (details.duration.empty())
        {
            const std::string secondsText = providerData.Value<std::string>(infoJson, "duration_secs", {});
            try
            {
                details.duration = FormatDuration(std::stoll(secondsText));
            }
            catch (...)
            {
                // Missing or malformed duration; leave it empty.
            }
        }

        std::string rating = providerData.Value<std::string>(infoJson, "rating", {});
        if (!rating.empty())
            details.rating = rating;

        std::string description = providerData.Value<std::string>(infoJson, "plot", item->Description);
        if (!description.empty())
            details.description = description;

        details.episode_count.clear();

        return true;
    }

    bool ItemDetailsBuilder::DrawMAGLive(const std::shared_ptr<LibraryItem>& item)
    {
        const auto& providerData = *item->ProviderData;
        auto& details = *m_Details;

        details.poster_url = item->Logo;
        if (details.poster_url.empty())
            details.poster_url = providerData.Value<std::string>("stream_icon", {});
        details.name = providerData.Value<std::string>("name", item->Name);

		return true;
    }

    bool ItemDetailsBuilder::DrawMAGMovie(const std::shared_ptr<LibraryItem>& item)
    {
        const auto& providerData = *item->ProviderData;
        auto& details = *m_Details;

        details.poster_url = item->Logo;
        if (details.poster_url.empty())
            details.poster_url = providerData.Value<std::string>("screenshot_uri", {});

        details.name = providerData.Value<std::string>("name", {});
        if (details.name.empty())
            details.name = providerData.Value<std::string>("o_name", {});
        if (details.name.empty())
            details.name = item->Name;

        details.year = providerData.Value<std::string>("year", {});
        if (details.year.size() > 4)
        {
            details.release_date = details.year;
            details.year.resize(4);
        }

        const std::string time = providerData.Value<std::string>("time", {});
        if (!time.empty())
        {
            try
            {
                details.duration = FormatDuration(std::stoll(time) * 60);
            }
            catch (...)
            {
                details.duration.clear();
            }
        }

        details.rating = providerData.Value<std::string>("rating_imdb", {});
        if (details.rating.empty())
            details.rating = providerData.Value<std::string>("rating_kinopoisk", {});

        // rating_mpaa is a content classification, not a numeric score.
        details.age_rating = providerData.Value<std::string>("rating_mpaa", {});
        if (details.age_rating.empty())
            details.age_rating = providerData.Value<std::string>("age", {});

        details.description = providerData.Value<std::string>("description", {});
        details.genre = providerData.Value<std::string>("genres_str", {});
        details.actor = providerData.Value<std::string>("actors", {});
        details.director = providerData.Value<std::string>("director", {});

        return true;
    }

    bool ItemDetailsBuilder::DrawMAGSeries(const std::shared_ptr<LibraryItem>& item)
    {
        return DrawMAGMovie(item);
    }

    bool ItemDetailsBuilder::DrawMAGSeason(const std::shared_ptr<LibraryItem>& item)
    {
        auto& workspace = m_App.GetWorkspace();
        BrowserNode* seasonNode = workspace.Tree().FindNode(item->Id);
        if (!seasonNode)
            seasonNode = workspace.Search().Tree().FindNode(item->Id);

        // A season inherits the details of its containing series.
        std::shared_ptr<LibraryItem> series;
        if (seasonNode && seasonNode->Parent)
        {
            const auto& parentItem = seasonNode->Parent->Item;
            if (parentItem && parentItem->ItemType() == LibraryItemType::Folder)
            {
                const auto folder = std::static_pointer_cast<Folder>(parentItem);
                if (folder->Type == FolderType::Series)
                {
                    series = parentItem;
                }
            }
        }

        if (!series || !series->ProviderData || !DrawMAGSeries(series))
            return false;

        const auto& providerData = *item->ProviderData;
        auto& details = *m_Details;

        std::string poster_url = item->Logo;
        if (poster_url.empty())
            poster_url = providerData.Value<std::string>("screenshot_uri", {});
        if (!poster_url.empty())
            details.poster_url = poster_url;

        std::string name = providerData.Value<std::string>("name", {});
        if (name.empty())
            name = providerData.Value<std::string>("o_name", {});
        if (name.empty())
            name = item->Name;
        if (!name.empty())
        {
            if (details.name.empty())
                details.name = name;
			else
				details.name += " | " + name;
        }

        std::string year = providerData.Value<std::string>("year", {});
		if (!year.empty())
			details.year = year;

        if (details.year.size() > 4)
        {
            details.release_date = details.year;
            details.year.resize(4);
        }

        const std::string time = providerData.Value<std::string>("time", {});
        if (!time.empty())
        {
            try
            {
                details.duration = FormatDuration(std::stoll(time) * 60);
            }
            catch (...)
            {
                details.duration.clear();
            }
        }

        std::string rating = providerData.Value<std::string>("rating_imdb", {});
        if (rating.empty())
            rating = providerData.Value<std::string>("rating_kinopoisk", {});
		if (!rating.empty())
            details.rating = rating;

        // rating_mpaa is a content classification, not a numeric score.
        std::string age_rating = providerData.Value<std::string>("rating_mpaa", {});
        if (age_rating.empty())
            age_rating = providerData.Value<std::string>("age", {});
		if (!age_rating.empty())
            details.age_rating = age_rating;

        std::string description = providerData.Value<std::string>("description", {});
        if (!description.empty())
            details.description = description;

        std::string genre = providerData.Value<std::string>("genres_str", {});
        if (!genre.empty())
            details.genre = genre;

        std::string actor = providerData.Value<std::string>("actors", {});
        if (!actor.empty())
            details.actor = actor;

        std::string director = providerData.Value<std::string>("director", {});
        if (!director.empty())
            details.director = director;

        const Json& json = providerData.Json();
        if (!json.is_object())
            return true;

        const auto seriesIt = json.find("series");
        if (seriesIt == json.end() || !seriesIt->is_array())
            return true;

        long long maximum = 0;
        for (const auto& value : *seriesIt)
        {
            try
            {
                long long number = 0;
                if (value.is_number_integer())
                    number = value.get<long long>();
                else if (value.is_string())
                    number = std::stoll(value.get<std::string>());
                maximum = std::max(maximum, number);
            }
            catch (...) {}
        }

        const auto count = maximum > 0 ? maximum : static_cast<long long>(seriesIt->size());
        if (count > 0)
            details.episode_count = std::to_string(count);

        return true;
    }

    bool ItemDetailsBuilder::DrawMAGEpisode(const std::shared_ptr<LibraryItem>& item)
    {
        auto& workspace = m_App.GetWorkspace();
        BrowserNode* episodeNode = workspace.Tree().FindNode(item->Id);
        if (!episodeNode)
            episodeNode = workspace.Search().Tree().FindNode(item->Id);

        // An episode inherits the details of its containing season.
        std::shared_ptr<LibraryItem> season;
        if (episodeNode && episodeNode->Parent)
        {
            const auto& parentItem = episodeNode->Parent->Item;
            if (parentItem && parentItem->ItemType() == LibraryItemType::Folder)
            {
                const auto folder = std::static_pointer_cast<Folder>(parentItem);
                if (folder->Type == FolderType::Season)
                {
                    season = parentItem;
                }
            }
        }

        if (!season || !season->ProviderData || !DrawMAGSeason(season))
            return false;

        const auto& providerData = *item->ProviderData;
        auto& details = *m_Details;

        if (details.name.empty())
            details.name = providerData.Value<std::string>("name", item->Name);
        else
            details.name += " | " + providerData.Value<std::string>("name", item->Name);

        details.duration.clear();
        details.episode_count.clear();

        return true;
    }

    bool ItemDetailsBuilder::DrawMAGVodSeries(const std::shared_ptr<LibraryItem>& item)
    {
        return DrawMAGMovie(item);
    }

    bool ItemDetailsBuilder::DrawMAGVodSeason(const std::shared_ptr<LibraryItem>& item)
    {
        auto& workspace = m_App.GetWorkspace();
        BrowserNode* seasonNode = workspace.Tree().FindNode(item->Id);
        if (!seasonNode)
            seasonNode = workspace.Search().Tree().FindNode(item->Id);

        // A vodseason inherits the details of its containing vodseries.
        std::shared_ptr<LibraryItem> series;
        if (seasonNode && seasonNode->Parent)
        {
            const auto& parentItem = seasonNode->Parent->Item;
            if (parentItem && parentItem->ItemType() == LibraryItemType::Folder)
            {
                const auto folder = std::static_pointer_cast<Folder>(parentItem);
                if (folder->Type == FolderType::VodSeries)
                {
                    series = parentItem;
                }
            }
        }

        if (!series || !series->ProviderData || !DrawMAGVodSeries(series))
            return false;

        const auto& providerData = *item->ProviderData;
        auto& details = *m_Details;

        if (details.name.empty())
            details.name = providerData.Value<std::string>("name", {});
        else
            details.name += " | " + providerData.Value<std::string>("name", {});

        details.episode_count = providerData.Value<std::string>("season_series", {});
        details.duration.clear();

        return true;
    }

    bool ItemDetailsBuilder::DrawMAGVodEpisode(const std::shared_ptr<LibraryItem>& item)
    {
        auto& workspace = m_App.GetWorkspace();
        BrowserNode* episodeNode = workspace.Tree().FindNode(item->Id);
        if (!episodeNode)
            episodeNode = workspace.Search().Tree().FindNode(item->Id);

        // A vodepisode inherits the details of its containing vodseason.
        std::shared_ptr<LibraryItem> season;
        if (episodeNode && episodeNode->Parent)
        {
            const auto& parentItem = episodeNode->Parent->Item;
            if (parentItem && parentItem->ItemType() == LibraryItemType::Folder)
            {
                const auto folder = std::static_pointer_cast<Folder>(parentItem);
                if (folder->Type == FolderType::VodSeason)
                {
                    season = parentItem;
                }
            }
        }

        if (!season || !season->ProviderData || !DrawMAGVodSeason(season))
            return false;

        const auto& providerData = *item->ProviderData;
        auto& details = *m_Details;

		if (details.name.empty())
			details.name = providerData.Value<std::string>("name", {});
		else
			details.name += " | " + providerData.Value<std::string>("name", {});        

        //details.duration.clear();
        details.episode_count.clear();

        return true;
    }
}
