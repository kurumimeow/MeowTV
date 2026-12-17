#include "XtreamProvider.hpp"
#include "../../epg/EPGModel.hpp"
#include "../../core/FiberPool.hpp"
#include "../../media/Folder.hpp"
#include "../../media/Media.hpp"
#include "../../profiles/Profile.hpp"
#include "../../providers/data/ProviderData.hpp"
#include "../../utils/Base64.hpp"
#include "../../epg/EPGProgram.hpp"
#include "../../utils/ObjectIdGenerator.hpp"
#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <format>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace MeowTV
{
    namespace
    {
        const nlohmann::json* FindEPGArray(const nlohmann::json& response)
        {
            const nlohmann::json* value = &response;
            for (int depth = 0; depth < 4 && value->is_object(); ++depth)
            {
                bool found = false;
                for (const auto key : { "epg_listings", "epg", "data" })
                {
                    const auto it = value->find(key);
                    if (it != value->end())
                    {
                        value = &*it;
                        found = true;
                        break;
                    }
                }
                if (!found)
                    break;
            }
            return value->is_array() ? value : nullptr;
        }

        std::int64_t ParseInteger(std::string_view value)
        {
            std::int64_t result = 0;

            const auto [pointer, error] = std::from_chars(value.data(), value.data() + value.size(), result);

            if (error != std::errc{} || pointer != value.data() + value.size())
            {
                return 0;
            }

            return result;
        }
    }

    XtreamProvider::XtreamProvider(const XtreamProfile& profile) :
        m_Profile(profile),
        m_Api(profile)
    {
    }

    bool XtreamProvider::Load(ProviderResult& result)
    {
        result.Clear();
        m_Ids.Reset();
        m_EPGChannelMap.clear();

        const auto liveRoot = CreateSection(result, m_Ids, "Live", CategoryType::Live);
        const auto vodRoot = CreateSection(result, m_Ids, "Movies", CategoryType::Vod);
        const auto seriesRoot = CreateSection(result, m_Ids, "Series", CategoryType::Series);

        // Each section gets its own ProviderResult because std::vector is not
        // safe for concurrent writes. The three results are merged after all
        // section fibers have finished.
        ProviderResult liveResult;
        ProviderResult vodResult;
        ProviderResult seriesResult;

        auto group = FiberPool::CreateGroup();

        FiberPool::Push(
            [this, &liveResult, liveRoot]
            {
                LoadLive(liveResult, m_Ids, liveRoot);
            },
            group);

        FiberPool::Push(
            [this, &vodResult, vodRoot]
            {
                LoadVod(vodResult, m_Ids, vodRoot);
            },
            group);

        FiberPool::Push(
            [this, &seriesResult, seriesRoot]
            {
                LoadSeries(seriesResult, m_Ids, seriesRoot);
            },
            group);

        FiberPool::Wait(group);

        const bool loaded = !liveResult.Empty() || !vodResult.Empty() || !seriesResult.Empty();

        result.Append(std::move(liveResult));
        result.Append(std::move(vodResult));
        result.Append(std::move(seriesResult));

        return loaded;
    }

    bool XtreamProvider::LoadEPG(EPGModel& result)
    {
        result.Clear();
        if (m_EPGChannelMap.empty())
            return false;

        const auto xml = m_Api.GetXMLTV();
        if (!xml || xml->empty())
            return false;

        std::unordered_set<std::string> channelIds;
        channelIds.reserve(m_EPGChannelMap.size());
        for (const auto& [channelId, streamIds] : m_EPGChannelMap)
        {
            if (!streamIds.empty())
                channelIds.emplace(channelId);
        }

        const auto entriesByEPGChannel = m_Parser.ParseXMLTV(*xml, channelIds);
        bool added = false;

        for (const auto& [epgChannelId, entries] : entriesByEPGChannel)
        {
            const auto streamIt = m_EPGChannelMap.find(epgChannelId);
            if (streamIt == m_EPGChannelMap.end())
                continue;

            for (const auto& streamId : streamIt->second)
            {
                for (const auto& entry : entries)
                {
                    std::shared_ptr<EPGProgram> program;
                    if (!BuildEPGProgram(entry, program))
                        continue;

                    result.Add(streamId, std::move(program));
                    added = true;
                }
            }
        }

        return added;
    }

    bool XtreamProvider::LoadExtendedEPG(const Media& media, EPGModel& result)
    {
        result.Clear();
        
        if (!media.ProviderData)
            return false;

        const auto channelId = media.ProviderData->Value<std::string>("stream_id", "");

        if (channelId.empty())
            return false;

        const auto response = m_Api.GetSimpleDataTable(channelId);
        if (!response)
            return false;

        const auto* entries = FindEPGArray(*response);
        if (!entries)
            return false;

        bool added = false;

        for (const auto& json : *entries)
        {
            XtreamEPGEntry entry;
            entry.Info = json;

            std::shared_ptr<EPGProgram> program;
            if (!BuildEPGProgram(entry, program))
                continue;

            result.Add(channelId, std::move(program));
            added = true;
        }

        return added;
    }

    bool XtreamProvider::BuildEPGProgram(const XtreamEPGEntry& entry, std::shared_ptr<EPGProgram>& output) const
    {
        output.reset();

        if (!entry.Info.is_object())
            return false;

        // ProviderData already provides typed access to the raw provider JSON,
        // including converting numeric IDs to strings.
        auto data = std::make_unique<ProviderData>();
        data->Json() = entry.Info;

        const auto start = ParseInteger(data->Value<std::string>("start_timestamp", ""));
        const auto stop = ParseInteger(data->Value<std::string>("stop_timestamp", ""));
        if (start <= 0 || stop <= start)
            return false;

        auto program = std::make_shared<EPGProgram>();
        program->Id = data->Value<std::string>("id", "");
        if (program->Id.empty())
            program->Id = data->Value<std::string>("epg_id", "");

        auto title = data->Value<std::string>("title", "");
        auto description = data->Value<std::string>("description", "");

        // XMLTV and JSON fields may be either plain text or Base64. Decode
        // only when the bytes form valid readable UTF-8; otherwise preserve
        // the original value.
        if (auto decoded = Base64::Decode(title))
            title = std::move(*decoded);

        if (auto decoded = Base64::Decode(description))
            description = std::move(*decoded);

        program->Name = std::move(title);
        program->Description = std::move(description);
        program->StartTimestamp = start;
        program->StopTimestamp = stop;
        program->EPGData = std::move(data);

        output = std::move(program);

        return true;
    }

    bool XtreamProvider::LoadChildren(const Folder& folder, ProviderResult& result)
    {
        result.Clear();

        if (!folder.ProviderData)
            return false;

        if (folder.Type == FolderType::Category)
        {
            switch (folder.Category)
            {
            case CategoryType::Live:
                return LoadLiveChildren(folder, result);

            case CategoryType::Vod:
                return LoadVodChildren(folder, result);

            case CategoryType::Series:
                return LoadSeriesChildren(folder, result);

            default:
                return false;
            }
        }

        if (folder.Type == FolderType::Series)
            return LoadSeriesChildren(folder, result);

        return false;
    }

    bool XtreamProvider::LoadDetails(const ProviderData& data, ProviderData& result)
    {
        const auto streamId = data.Value<std::string>("stream_id", {});

        if (streamId.empty())
            return false;

        const auto response = m_Api.GetVodInfo(streamId);

        if (!response)
            return false;

        auto root = *response;

        if (!root.is_object())
            return false;

        result.Json() = data.Json();
        result.Json()["extended_info"] = std::move(root);

        return true;
    }

    ObjectId XtreamProvider::CreateSection(ProviderResult& result, ObjectIdGenerator& ids, std::string_view name, CategoryType categoryType)
    {
        auto folder = result.Add<Folder>();

        folder->Id = ids.Next();
        folder->ParentId = RootObjectId;
        folder->Name = std::string(name);
        folder->Type = FolderType::Category;
        folder->Category = categoryType;

        folder->ChildrenLoaded = true;
        folder->ChildrenLoading = false;

        return folder->Id;
    }


    bool XtreamProvider::LoadLive(ProviderResult& result, ObjectIdGenerator& ids, ObjectId root)
    {
        std::vector<XtreamEntry> categories;
        std::vector<XtreamEntry> streams;

        auto group = FiberPool::CreateGroup();

        FiberPool::Push(
            [this, &categories]
            {
                if (const auto json = m_Api.GetLiveCategories())
                    categories = m_Parser.Parse(*json);                
            },
            group);

        FiberPool::Push(
            [this, &streams]
            {
                if (const auto json = m_Api.GetLiveStreams())
                    streams = m_Parser.Parse(*json);                
            },
            group);

        FiberPool::Wait(group);

        return BuildLiveLibrary(categories, streams, root, result, ids);
    }

    bool XtreamProvider::LoadVod(ProviderResult& result, ObjectIdGenerator& ids, ObjectId root)
    {
        std::vector<XtreamEntry> categories;
        std::vector<XtreamEntry> streams;

        auto group = FiberPool::CreateGroup();

        FiberPool::Push(
            [this, &categories]
            {
                if (const auto json = m_Api.GetVodCategories())
                    categories = m_Parser.Parse(*json);                
            },
            group);

        FiberPool::Push(
            [this, &streams]
            {
                if (const auto json = m_Api.GetVodStreams())
                    streams = m_Parser.Parse(*json);                
            },
            group);

        FiberPool::Wait(group);

        return BuildVodLibrary(categories, streams, root, result, ids);
    }

    bool XtreamProvider::LoadSeries(ProviderResult& result, ObjectIdGenerator& ids, ObjectId root)
    {
        std::vector<XtreamEntry> categories;
        std::vector<XtreamEntry> series;

        auto group = FiberPool::CreateGroup();

        FiberPool::Push(
            [this, &categories]
            {
                if (const auto json = m_Api.GetSeriesCategories())
                    categories = m_Parser.Parse(*json);
            },
            group);

        FiberPool::Push(
            [this, &series]
            {
                if (const auto json = m_Api.GetSeries())
                    series = m_Parser.Parse(*json);
            },
            group);

        FiberPool::Wait(group);

        return BuildSeriesLibrary(categories, series, root, result, ids);
    }

    bool XtreamProvider::LoadLiveChildren(const Folder& folder, ProviderResult& result)
    {
        if (!folder.ProviderData)
            return false;

        const auto categoryId = folder.ProviderData->Value<std::string>("category_id", "");

        if (categoryId.empty())
            return false;

        const auto response = m_Api.GetLiveStreams(categoryId);

        if (!response)
            return false;

        const auto streams = m_Parser.Parse(*response);

        for (const auto& entry : streams)
        {
            auto mediaData = std::make_unique<ProviderData>();
            mediaData->Json() = entry.Info;

            auto media = result.Add<Media>();

            media->Id = m_Ids.Next();
            media->ParentId = folder.Id;
            media->Name = mediaData->Value<std::string>("name", "");
            media->Provider = ProviderType::Xtream;
            media->Type = MediaType::Live;
            media->ProviderData = std::move(mediaData);
        }

        return true;
    }

    bool XtreamProvider::LoadVodChildren(const Folder& folder, ProviderResult& result)
    {
        if (!folder.ProviderData)
            return false;

        const auto categoryId = folder.ProviderData->Value<std::string>("category_id", "");

        if (categoryId.empty())
            return false;

        const auto response = m_Api.GetVodStreams(categoryId);

        if (!response)
            return false;

        const auto streams = m_Parser.Parse(*response);

        for (const auto& entry : streams)
        {
            auto mediaData = std::make_unique<ProviderData>();
            mediaData->Json() = entry.Info;

            auto media = result.Add<Media>();

            media->Id = m_Ids.Next();
            media->ParentId = folder.Id;
            media->Name = mediaData->Value<std::string>("name", "");
            media->Provider = ProviderType::Xtream;
            media->Type = MediaType::Movie;
            media->DetailsLoaded = false;
            media->DetailsLoading = false;
            media->ProviderData = std::move(mediaData);
        }

        return true;
    }

    bool XtreamProvider::LoadSeriesChildren(const Folder& folder, ProviderResult& result)
    {
        if (!folder.ProviderData)
            return false;

        const auto& data = *folder.ProviderData;

        if (folder.Type == FolderType::Category)
        {
            const auto categoryId = data.Value<std::string>("category_id", "");

            if (categoryId.empty())
                return false;

            const auto response = m_Api.GetSeries(categoryId);

            if (!response)
                return false;

            const auto series = m_Parser.Parse(*response);

            for (const auto& entry : series)
            {
                auto seriesData = std::make_unique<ProviderData>();

                seriesData->Json() = entry.Info;

                auto seriesFolder = result.Add<Folder>();

                seriesFolder->Id = m_Ids.Next();
                seriesFolder->ParentId = folder.Id;
                seriesFolder->Name = seriesData->Value<std::string>("name", "Unnamed Series");
                seriesFolder->Type = FolderType::Series;

                seriesFolder->ChildrenLoaded = false;
                seriesFolder->ChildrenLoading = false;

                seriesFolder->ProviderData = std::move(seriesData);
            }

            return true;
        }


        if (folder.Type != FolderType::Series)
            return false;

        const auto seriesId = data.Value<std::string>("series_id", "");

        if (seriesId.empty())
            return false;

        const auto response = m_Api.GetSeriesInfo(seriesId);

        if (!response)
            return false;

        auto root = *response;

        if (!root.is_object())
        {
            return false;
        }

        const auto seasonsIt = root.find("seasons");
        const auto episodesIt = root.find("episodes");

        // Store all season metadata first.
        // Every item removed from this map later means that season was already created from episodes.
        std::unordered_map<std::string, const nlohmann::json*> seasonMetadata;

        if (seasonsIt != root.end() && seasonsIt->is_array())
        {
            for (const auto& seasonJson : *seasonsIt)
            {
                if (!seasonJson.is_object())
                    continue;

                const auto numberIt = seasonJson.find("season_number");

                if (numberIt == seasonJson.end())
                {
                    continue;
                }

                std::string seasonNumber;

                if (numberIt->is_number_integer())
                {
                    seasonNumber = std::to_string(numberIt->get<int>());
                }
                else if (numberIt->is_string())
                {
                    seasonNumber = numberIt->get<std::string>();
                }

                if (!seasonNumber.empty())
                {
                    seasonMetadata.emplace(seasonNumber, &seasonJson);
                }
            }
        }

        // Episodes have priority.
        // If episodes say a season exists, create it from the episode structure first.
        if (episodesIt != root.end() && episodesIt->is_object())
        {
            for (auto it = episodesIt->begin(); it != episodesIt->end(); ++it)
            {
                const std::string seasonNumber = it.key();

                const auto& episodeArray = it.value();

                if (!episodeArray.is_array())
                    continue;

                auto seasonData = std::make_unique<ProviderData>();

                const auto metadataIt = seasonMetadata.find(seasonNumber);

                if (metadataIt != seasonMetadata.end())
                {
                    seasonData->Json() = *metadataIt->second;

                    // Remove it because this season is now accounted for.
                    // Whatever remains after the episode loop represents seasons with no episodes.
                    seasonMetadata.erase(metadataIt);
                }
                else
                {
                    // Provider has episodes for this season, but didn't list it under "seasons".
                    // Create fallback metadata.
                    seasonData->Json() =
                    {
                        {
                            "season_number",
                            seasonNumber
                        },
                        {
                            "name",
                            std::format("Season {}", seasonNumber)
                        }
                    };
                }

                auto season = result.Add<Folder>();

                season->Id = m_Ids.Next();
                season->ParentId = folder.Id;
                season->Name = seasonData->Value<std::string>("name", std::format("Season {}", seasonNumber));
                season->Logo = seasonData->Value<std::string>("cover", "");
                season->Type = FolderType::Season;

                season->ChildrenLoaded = true;
                season->ChildrenLoading = false;

                season->ProviderData = std::move(seasonData);

                for (const auto& episodeJson : episodeArray)
                {
                    if (!episodeJson.is_object())
                        continue;

                    auto episodeData = std::make_unique<ProviderData>();

                    episodeData->Json() = episodeJson;

                    const auto episodeNumber = episodeData->Value<std::string>("episode_num", {});

                    auto episode = result.Add<Media>();

                    episode->Id = m_Ids.Next();
                    episode->ParentId = season->Id;
                    episode->Name = episodeData->Value<std::string>("title", episodeNumber.empty() ? "Episode" : std::format("Episode {}", episodeNumber));
                    episode->Provider = ProviderType::Xtream;
                    episode->Type = MediaType::Episode;

                    const auto infoIt = episodeJson.find("info");

                    if (infoIt != episodeJson.end() && infoIt->is_object())
                    {
                        episode->Logo = infoIt->value("movie_image", std::string{});
                        episode->Description = infoIt->value("plot", std::string{});
                    }

                    episode->ProviderData = std::move(episodeData);
                }
            }
        }

        // Any seasons still remaining here were declared in "seasons", but had no corresponding entry in "episodes".
        // Create empty season folders for them.
        for (const auto& [seasonNumber, seasonJson] : seasonMetadata)
        {
            auto seasonData = std::make_unique<ProviderData>();

            seasonData->Json() = *seasonJson;

            auto season = result.Add<Folder>();

            season->Id = m_Ids.Next();
            season->ParentId = folder.Id;
            season->Name = seasonData->Value<std::string>("name", std::format("Season {}", seasonNumber));
            season->Logo = seasonData->Value<std::string>("cover", "");
            season->Type = FolderType::Season;

            // We already know there are currently no episodes for this season.
            season->ChildrenLoaded = true;
            season->ChildrenLoading = false;

            season->ProviderData = std::move(seasonData);
        }

        return true;
    }

    bool XtreamProvider::BuildLiveLibrary(
        const std::vector<XtreamEntry>& categories,
        const std::vector<XtreamEntry>& streams,
        ObjectId root,
        ProviderResult& result,
        ObjectIdGenerator& ids)
    {
        if (categories.empty() && streams.empty())
            return false;

        std::unordered_map<std::string, std::shared_ptr<Folder>> folders;
        ObjectId otherFolderId = RootObjectId;

        // Build every real Xtream category up front. The initial
        // GetLiveStreams() response already contains all live items, so
        // keeping those items in their real category folders avoids making
        // one request per category later when searching.
        for (const auto& entry : categories)
        {
            auto data = std::make_unique<ProviderData>();
            data->Json() = entry.Info;

            const auto categoryId = data->Value<std::string>("category_id", "");

            if (categoryId.empty() || folders.contains(categoryId))
                continue;

            auto folder = result.Add<Folder>();

            folder->Id = ids.Next();
            folder->ParentId = root;
            folder->Name = data->Value<std::string>("category_name", "");
            folder->Type = FolderType::Category;
            folder->Category = CategoryType::Live;
            folder->ChildrenLoaded = false;
            folder->ChildrenLoading = false;
            folder->ProviderData = std::move(data);

            folders.emplace(categoryId, folder);
        }

        // Keep orphan streams in the synthetic Other folder. Every normal
        // category item is now retained under its actual category.
        for (const auto& entry : streams)
        {
            auto data = std::make_unique<ProviderData>();
            data->Json() = entry.Info;

            const auto streamId = data->Value<std::string>("stream_id", "");
            const auto epgChannelId = data->Value<std::string>("epg_channel_id", "");
            if (!streamId.empty() && !epgChannelId.empty())
            {
                auto& streamIds = m_EPGChannelMap[epgChannelId];
                if (std::find(streamIds.begin(), streamIds.end(), streamId) == streamIds.end())
                    streamIds.emplace_back(streamId);
            }

            const auto categoryId = data->Value<std::string>("category_id", "");

            ObjectId parentId = RootObjectId;

            if (!categoryId.empty())
            {
                const auto it = folders.find(categoryId);

                if (it != folders.end())
                {
                    parentId = it->second->Id;
                    it->second->ChildrenLoaded = true;
                }
            }

            if (parentId == RootObjectId)
            {
                if (otherFolderId == RootObjectId)
                {
                    auto folder = result.Add<Folder>();

                    folder->Id = ids.Next();
                    folder->ParentId = root;
                    folder->Name = "Other";
                    folder->Type = FolderType::Category;
                    folder->Category = CategoryType::Live;
                    folder->ChildrenLoaded = true;
                    folder->ChildrenLoading = false;

                    // Synthetic MeowTV folder: intentionally no provider
                    // category data because it has no remote category id.
                    otherFolderId = folder->Id;
                }

                parentId = otherFolderId;
            }

            auto media = result.Add<Media>();

            media->Id = ids.Next();
            media->ParentId = parentId;
            media->Name = data->Value<std::string>("name", "");
            media->Logo = data->Value<std::string>("stream_icon", "");
            media->Provider = ProviderType::Xtream;
            media->Type = MediaType::Live;
            media->ProviderData = std::move(data);
        }

        return !result.Empty();
    }

    bool XtreamProvider::BuildVodLibrary(
        const std::vector<XtreamEntry>& categories,
        const std::vector<XtreamEntry>& streams,
        ObjectId root,
        ProviderResult& result,
        ObjectIdGenerator& ids)
    {
        if (categories.empty() && streams.empty())
            return false;

        std::unordered_map<std::string, std::shared_ptr<Folder>> folders;
        ObjectId otherFolderId = RootObjectId;

        for (const auto& entry : categories)
        {
            auto data = std::make_unique<ProviderData>();
            data->Json() = entry.Info;

            const auto categoryId = data->Value<std::string>("category_id", "");

            if (categoryId.empty() || folders.contains(categoryId))
                continue;

            auto folder = result.Add<Folder>();

            folder->Id = ids.Next();
            folder->ParentId = root;
            folder->Name = data->Value<std::string>("category_name", "");
            folder->Type = FolderType::Category;
            folder->Category = CategoryType::Vod;
            folder->ChildrenLoaded = false;
            folder->ChildrenLoading = false;
            folder->ProviderData = std::move(data);

            folders.emplace(categoryId, folder);
        }

        // The initial VOD response already contains the complete item list.
        // Keep normal items under their real category and only send true
        // orphans to the synthetic Other folder.
        for (const auto& entry : streams)
        {
            auto data = std::make_unique<ProviderData>();
            data->Json() = entry.Info;

            const auto categoryId =
                data->Value<std::string>("category_id", "");

            ObjectId parentId = RootObjectId;

            if (!categoryId.empty())
            {
                const auto it = folders.find(categoryId);

                if (it != folders.end())
                {
                    parentId = it->second->Id;
                    it->second->ChildrenLoaded = true;
                }
            }

            if (parentId == RootObjectId)
            {
                if (otherFolderId == RootObjectId)
                {
                    auto folder = result.Add<Folder>();

                    folder->Id = ids.Next();
                    folder->ParentId = root;
                    folder->Name = "Other";
                    folder->Type = FolderType::Category;
                    folder->Category = CategoryType::Vod;
                    folder->ChildrenLoaded = true;
                    folder->ChildrenLoading = false;

                    otherFolderId = folder->Id;
                }

                parentId = otherFolderId;
            }

            auto media = result.Add<Media>();

            media->Id = ids.Next();
            media->ParentId = parentId;
            media->Name = data->Value<std::string>("name", "");
            media->Provider = ProviderType::Xtream;
            media->Type = MediaType::Movie;
            media->DetailsLoaded = false;
            media->DetailsLoading = false;
            media->ProviderData = std::move(data);
        }

        return !result.Empty();
    }

    bool XtreamProvider::BuildSeriesLibrary(
        const std::vector<XtreamEntry>& categories,
        const std::vector<XtreamEntry>& series,
        ObjectId root,
        ProviderResult& result,
        ObjectIdGenerator& ids)
    {
        if (categories.empty() && series.empty())
            return false;

        std::unordered_map<std::string, std::shared_ptr<Folder>> folders;
        ObjectId otherFolderId = RootObjectId;

        for (const auto& entry : categories)
        {
            auto data = std::make_unique<ProviderData>();
            data->Json() = entry.Info;

            const auto categoryId = data->Value<std::string>("category_id", "");

            if (categoryId.empty() || folders.contains(categoryId))
                continue;

            auto folder = result.Add<Folder>();

            folder->Id = ids.Next();
            folder->ParentId = root;
            folder->Name = data->Value<std::string>("category_name", "");
            folder->Type = FolderType::Category;
            folder->Category = CategoryType::Series;
            folder->ChildrenLoaded = false;
            folder->ChildrenLoading = false;
            folder->ProviderData = std::move(data);

            folders.emplace(categoryId, folder);
        }

        // The initial series response already contains the full first-level
        // series list. Keep each series under its real category. The series
        // folders themselves remain lazy because their season/episode data
        // is a separate request.
        for (const auto& entry : series)
        {
            auto data = std::make_unique<ProviderData>();
            data->Json() = entry.Info;

            const auto categoryId =
                data->Value<std::string>("category_id", "");

            ObjectId parentId = RootObjectId;

            if (!categoryId.empty())
            {
                const auto it = folders.find(categoryId);

                if (it != folders.end())
                {
                    parentId = it->second->Id;
                    it->second->ChildrenLoaded = true;
                }
            }

            if (parentId == RootObjectId)
            {
                if (otherFolderId == RootObjectId)
                {
                    auto folder = result.Add<Folder>();

                    folder->Id = ids.Next();
                    folder->ParentId = root;
                    folder->Name = "Other";
                    folder->Type = FolderType::Category;
                    folder->Category = CategoryType::Series;
                    folder->ChildrenLoaded = true;
                    folder->ChildrenLoading = false;

                    // Synthetic MeowTV folder. It intentionally has no
                    // provider category id.
                    otherFolderId = folder->Id;
                }

                parentId = otherFolderId;
            }

            auto seriesFolder = result.Add<Folder>();

            seriesFolder->Id = ids.Next();
            seriesFolder->ParentId = parentId;
            seriesFolder->Name = data->Value<std::string>("name", "Unnamed Series");
            seriesFolder->Type = FolderType::Series;
            seriesFolder->ChildrenLoaded = false;
            seriesFolder->ChildrenLoading = false;
            seriesFolder->ProviderData = std::move(data);
        }

        return !result.Empty();
    }

    std::string XtreamProvider::BuildPlaybackUrl(const Media& media)
    {
        if (!media.ProviderData)
            return {};

        switch (media.Type)
        {
        case MediaType::Live:
            return std::format(
                "{}/live/{}/{}/{}.ts",
                m_Profile.Server,
                m_Profile.Username,
                m_Profile.Password,
                media.ProviderData->Value<std::string>("stream_id", {}));

        case MediaType::Movie:
            return std::format(
                "{}/movie/{}/{}/{}.{}",
                m_Profile.Server,
                m_Profile.Username,
                m_Profile.Password,
                media.ProviderData->Value<std::string>("stream_id", {}),
                media.ProviderData->Value<std::string>("container_extension", "mp4"));

        case MediaType::Episode:
            return std::format(
                "{}/series/{}/{}/{}.{}",
                m_Profile.Server,
                m_Profile.Username,
                m_Profile.Password,
                media.ProviderData->Value<std::string>("id", {}),
                media.ProviderData->Value<std::string>("container_extension", "mp4"));

        default:
            return {};
        }
    }
}