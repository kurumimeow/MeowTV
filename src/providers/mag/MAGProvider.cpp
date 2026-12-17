#include "MAGProvider.hpp"
#include "../../epg/EPGModel.hpp"
#include "../../epg/EPGProgram.hpp"
#include "../../core/FiberPool.hpp"
#include "../../media/Folder.hpp"
#include "../../media/Media.hpp"
#include "../../profiles/Profile.hpp"
#include "../../providers/data/ProviderData.hpp"
#include "../../utils/Base64.hpp"
#include <cctype>
#include <charconv>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include <iostream>
#include <unordered_map>

namespace MeowTV
{
    namespace
    {
        std::int64_t ParseInteger(std::string_view value)
        {
            std::int64_t result = 0;

            const auto [pointer, error] =
                std::from_chars(
                    value.data(),
                    value.data() + value.size(),
                    result);

            if (error != std::errc{} ||
                pointer != value.data() + value.size())
            {
                return 0;
            }

            return result;
        }

        bool ParseBoolean(std::string_view value)
        {
            return value == "1" || value == "true" || value == "True";
        }

        std::string BuildPosterUrl(std::string_view portalUrl, std::string screenshotUri)
        {
            if (screenshotUri.empty() || screenshotUri.find("://") != std::string::npos)
            {
                return screenshotUri;
            }

            std::string portal(portalUrl);

            constexpr std::string_view suffixes[] =
            {
                "/stalker_portal/c/index.html",
                "/stalker_portal/c",
                "/stalker_portal",
                "/server/load.php",
                "/portal.php",
                "/c/index.html",
                "/index.html",
                "/c"
            };

            bool removedSuffix = true;

            while (removedSuffix)
            {
                removedSuffix = false;

                while (!portal.empty() && portal.back() == '/')
                {
                    portal.pop_back();
                }

                for (const auto suffix : suffixes)
                {
                    if (portal.ends_with(suffix))
                    {
                        portal.resize(portal.size() - suffix.size());
                        removedSuffix = true;

                        break;
                    }
                }
            }

            while (!portal.empty() && portal.back() == '/')
                portal.pop_back();

            if (screenshotUri.front() != '/')
                screenshotUri.insert(screenshotUri.begin(), '/');

            return portal + screenshotUri;
        }

        std::string BuildLogoUrl(std::string_view portalUrl, std::string logoUri)
        {
            if (logoUri.empty() || logoUri.find("://") != std::string::npos)
                return logoUri;

            return BuildPosterUrl(portalUrl, "/stalker_portal/misc/logos/320/" + logoUri);
        }

        bool EqualsIgnoreCase(std::string_view left, std::string_view right)
        {
            if (left.size() != right.size())
                return false;

            for (std::size_t index = 0; index < left.size(); ++index)
            {
                const auto leftCharacter = static_cast<unsigned char>(left[index]);

                const auto rightCharacter = static_cast<unsigned char>(right[index]);

                if (std::tolower(leftCharacter) != std::tolower(rightCharacter))
                {
                    return false;
                }
            }

            return true;
        }

        std::string LiveCategoryId(const ProviderData& data)
        {
            auto categoryId = data.Value<std::string>("tv_genre_id", "");

            if (categoryId.empty())
            {
                categoryId = data.Value<std::string>("genre_id", "");
            }

            if (categoryId.empty())
            {
                categoryId = data.Value<std::string>("category_id", "");
            }

            return categoryId;
        }
    }

    MAGProvider::MAGProvider(const MAGProfile& profile) :
        m_Profile(profile),
        m_Api(profile)
    {
    }

    bool MAGProvider::Load(ProviderResult& result)
    {
        result.Clear();
        m_Ids.Reset();

        if (!m_Api.Authenticate())
            return false;

        const auto liveRoot = CreateSection(result, m_Ids, "Live", CategoryType::Live);
        const auto vodRoot = CreateSection(result, m_Ids, "Movies", CategoryType::Vod);
        const auto seriesRoot = CreateSection(result, m_Ids, "Series", CategoryType::Series);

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

        const bool loaded =
            !liveResult.Empty() ||
            !vodResult.Empty() ||
            !seriesResult.Empty();

        result.Append(std::move(liveResult));
        result.Append(std::move(vodResult));
        result.Append(std::move(seriesResult));

        return loaded;
    }

    bool MAGProvider::LoadEPG(EPGModel& result)
    {
        result.Clear();

        const auto response = m_Api.GetEPGInfo();

        if (!response || !response->is_object())
            return false;

        const auto dataIt = response->find("data");

        if (dataIt == response->end() || !dataIt->is_object())
        {
            return false;
        }

        bool added = false;

        for (const auto& [channelId, programs] : dataIt->items())
        {
            if (!programs.is_array())
                continue;

            for (const auto& json : programs)
            {
                MAGEPGEntry entry;
                entry.Info = json;

                std::shared_ptr<EPGProgram> program;
                if (!BuildEPGProgram(entry, program))
                    continue;

                result.Add(channelId, std::move(program));
                added = true;
            }
        }

        return added;
    }

    bool MAGProvider::LoadExtendedEPG(const Media& media, EPGModel& result)
    {
        result.Clear();

        if (!media.ProviderData)
            return false;

        const auto channelId = media.ProviderData->Value<std::string>("id", "");
        if (channelId.empty())
            return false;

        const auto response = m_Api.GetShortEPG(channelId);
        if (!response)
            return false;

        const nlohmann::json* programs = &*response;

        if (programs->is_object())
        {
            auto dataIt = programs->find("data");

            if (dataIt != programs->end())
            {
                programs = &*dataIt;
            }
            else
            {
                auto epgIt = programs->find("epg");

                if (epgIt != programs->end())
                    programs = &*epgIt;
            }
        }

        if (programs->is_object())
        {
            auto epgIt = programs->find("epg");

            if (epgIt != programs->end())
            {
                programs = &*epgIt;
            }
            else
            {
                const std::string key(channelId);
                auto channelIt = programs->find(key);

                if (channelIt != programs->end())
                    programs = &*channelIt;
            }
        }

        if (!programs->is_array())
            return false;

        bool added = false;

        for (const auto& json : *programs)
        {
            MAGEPGEntry entry;
            entry.Info = json;

            std::shared_ptr<EPGProgram> program;

            if (!BuildEPGProgram(entry, program))
                continue;

            result.Add(channelId, std::move(program));
            added = true;
        }

        return added;
    }

    bool MAGProvider::BuildEPGProgram(const MAGEPGEntry& entry, std::shared_ptr<EPGProgram>& output)
    {
        output.reset();

        if (!entry.Info.is_object())
            return false;

        auto data = std::make_unique<ProviderData>();

        data->Json() = entry.Info;

        auto program = std::make_shared<EPGProgram>();

        program->Id = data->Value<std::string>("real_id", "");

        if (program->Id.empty())
        {
            program->Id = data->Value<std::string>("id", "");
        }

        program->Name = data->Value<std::string>("name", "");
        program->Description = data->Value<std::string>("descr", "");
        const auto startTimestamp = ParseInteger(data->Value<std::string>("start_timestamp", ""));
        const auto stopTimestamp = ParseInteger(data->Value<std::string>("stop_timestamp", ""));

        if (startTimestamp <= 0 || stopTimestamp <= startTimestamp)
        {
            return false;
        }

        program->StartTimestamp = startTimestamp;
        program->StopTimestamp = stopTimestamp;

        program->EPGData = std::move(data);

        output = std::move(program);

        return true;
    }

    bool MAGProvider::LoadChildren(const Folder& folder, ProviderResult& result)
    {
        result.Clear();

        if (!folder.ProviderData)
            return false;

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

    bool MAGProvider::Search(std::string_view query, ProviderResult& result)
    {
        result.Clear();

        if (query.empty())
            return false;

        bool found = false;

        if (const auto response = m_Api.SearchVodItem(query))
        {
            if (response->is_array())
            {
                found |= BuildVodItems(m_Parser.Parse(*response), RootObjectId, result, m_Ids);
            }
        }

        if (const auto response = m_Api.SearchSeriesItem(query))
        {
            if (response->is_array())
            {
                found |= BuildSeriesItems(m_Parser.Parse(*response), RootObjectId, result, m_Ids);
            }
        }

        return found && !result.Empty();
    }

    bool MAGProvider::LoadDetails(const ProviderData&, ProviderData&)
    {
        return false;
    }

    ObjectId MAGProvider::CreateSection(ProviderResult& result, ObjectIdGenerator& ids, std::string_view name, CategoryType categoryType)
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

    bool MAGProvider::LoadLive(ProviderResult& result, ObjectIdGenerator& ids, ObjectId root)
    {
        std::vector<MAGEntry> categories;
        std::vector<MAGEntry> streams;

        auto group = FiberPool::CreateGroup();

        FiberPool::Push(
            [this, &categories]
            {
                if (const auto response = m_Api.GetLiveCategories())
                {
                    if (response->is_array())
                    {
                        categories = m_Parser.Parse(*response);
                    }
                }
            },
            group);

        FiberPool::Push(
            [this, &streams]
            {
                const auto response = m_Api.GetAllLiveChannels();

                if (!response || !response->is_array())
                {
                    return;
                }

                streams = m_Parser.Parse(*response);
            },
            group);

        FiberPool::Wait(group);

        return BuildLiveLibrary(categories, streams, root, result, ids);
    }

    bool MAGProvider::LoadVod(ProviderResult& result, ObjectIdGenerator& ids, ObjectId root)
    {
        const auto response = m_Api.GetVodCategories();

        if (!response || !response->is_array())
        {
            return false;
        }

        return BuildVodLibrary(m_Parser.Parse(*response), root, result, ids);
    }

    bool MAGProvider::LoadSeries(ProviderResult& result, ObjectIdGenerator& ids, ObjectId root)
    {
        const auto response = m_Api.GetSeriesCategories();

        if (!response || !response->is_array())
        {
            return false;
        }

        return BuildSeriesLibrary(m_Parser.Parse(*response), root, result, ids);
    }

    bool MAGProvider::LoadLiveChildren(const Folder& folder, ProviderResult& result)
    {
        if (!folder.ProviderData || folder.Type != FolderType::Category)
        {
            return false;
        }

        const auto& data = *folder.ProviderData;

        const auto categoryId = data.Value<std::string>("id", "");

        if (categoryId.empty())
            return false;

        const auto title = data.Value<std::string>("title", "");
        const auto alias = data.Value<std::string>("alias", "");

        const bool isAllCategory = categoryId == "*" || EqualsIgnoreCase(title, "all") || EqualsIgnoreCase(alias, "all");

        std::optional<nlohmann::json> response;

        if (isAllCategory)
        {
            std::cout
                << "MAG Live All category: "
                "trying get_all_channels\n";

            response = m_Api.GetAllLiveChannels();

            if (!response || !response->is_array() || response->empty())
            {
                std::cout
                    << "MAG get_all_channels returned "
                    "no data; falling back to "
                    "get_ordered_list\n";

                response = m_Api.GetLiveChannels(categoryId);
            }
            else
            {
                std::cout
                    << "MAG get_all_channels loaded "
                    << response->size()
                    << " live channels\n";
            }
        }
        else
        {
            response = m_Api.GetLiveChannels(categoryId);
        }

        if (!response || !response->is_array())
        {
            return false;
        }

        const auto streams = m_Parser.Parse(*response);

        for (const auto& entry : streams)
        {
            auto mediaData = std::make_unique<ProviderData>();

            mediaData->Json() = entry.Info;

            auto name = mediaData->Value<std::string>("name", "");

            if (name.empty())
            {
                name = mediaData->Value<std::string>("title", "");
            }

            auto media = result.Add<Media>();

            media->Id = m_Ids.Next();
            media->ParentId = folder.Id;
            media->Name = name.empty() ? "Unnamed" : std::move(name);
            media->Provider = ProviderType::MAG;
            media->Type = MediaType::Live;
            media->Logo = BuildLogoUrl(m_Profile.Portal, mediaData->Value<std::string>("logo", ""));

            if (media->Logo.empty())
            {
                media->Logo = mediaData->Value<std::string>("screenshot_uri", "");
            }

            if (media->Logo.empty())
            {
                media->Logo = mediaData->Value<std::string>("pic", "");
            }

            media->Description = mediaData->Value<std::string>("description", "");

            media->ProviderData = std::move(mediaData);
        }

        return true;
    }

    bool MAGProvider::LoadVodChildren(const Folder& folder, ProviderResult& result)
    {
        if (!folder.ProviderData)
            return false;

        const auto& data = *folder.ProviderData;

        if (folder.Type == FolderType::VodSeries)
        {
            return LoadVodSeasons(folder, result);
        }

        if (folder.Type == FolderType::VodSeason)
        {
            return LoadVodEpisodes(folder, result);
        }

        if (folder.Type != FolderType::Category)
        {
            return false;
        }

        const auto categoryId = data.Value<std::string>("id", "");

        if (categoryId.empty())
            return false;

        const auto response = m_Api.GetVodItems(categoryId);

        if (!response || !response->is_array())
        {
            return false;
        }

        const auto entries = m_Parser.Parse(*response);

        return BuildVodItems(entries, folder.Id, result, m_Ids);
    }

    bool MAGProvider::LoadSeriesChildren(const Folder& folder, ProviderResult& result)
    {
        if (!folder.ProviderData)
            return false;

        const auto& data = *folder.ProviderData;

        if (folder.Type == FolderType::Series)
        {
            return LoadSeasons(folder, result);
        }

        if (folder.Type == FolderType::Season)
        {
            return LoadEpisodes(folder, result);
        }

        if (folder.Type != FolderType::Category)
        {
            return false;
        }

        const auto categoryId = data.Value<std::string>("id", "");

        if (categoryId.empty())
            return false;

        const auto response = m_Api.GetSeriesItems(categoryId);

        if (!response || !response->is_array())
        {
            return false;
        }

        const auto entries = m_Parser.Parse(*response);

        return BuildSeriesItems(entries, folder.Id, result, m_Ids);
    }

    bool MAGProvider::LoadSeasons(const Folder& folder, ProviderResult& result)
    {
        if (!folder.ProviderData)
            return false;

        const auto& data = *folder.ProviderData;

        auto seriesId = data.Value<std::string>("id", "");

        if (seriesId.empty())
        {
            seriesId = data.Value<std::string>("movie_id", "");
        }

        if (seriesId.empty())
        {
            seriesId = data.Value<std::string>("video_id", "");
        }

        if (seriesId.empty())
            return false;

        const auto response = m_Api.GetSeasons(seriesId);

        if (!response || !response->is_array())
        {
            return false;
        }

        return BuildSeasons(m_Parser.Parse(*response), folder.Id, result, m_Ids);
    }

    bool MAGProvider::LoadEpisodes(const Folder& folder, ProviderResult& result)
    {
        if (!folder.ProviderData)
            return false;

        const auto& data = *folder.ProviderData;

        const auto seasonId = data.Value<std::string>("id", "");

        if (seasonId.empty())
            return false;

        auto seriesId = data.Value<std::string>("movie_id", "");

        if (seriesId.empty())
        {
            seriesId = data.Value<std::string>("video_id", "");
        }

        if (seriesId.empty())
        {
            seriesId = data.Value<std::string>("series_id", "");
        }

        // Common Stalker season IDs are formatted as <series-id>:<season>.
        if (seriesId.empty() || seriesId == seasonId)
        {
            const auto separator = seasonId.find(':');

            if (separator != std::string::npos && separator != 0)
            {
                seriesId = seasonId.substr(0, separator);
            }
            else if (seriesId == seasonId)
            {
                seriesId.clear();
            }
        }

        // Many portals return the episode numbers directly in the season item.
        const auto seriesIt = data.Json().find("series");

        if (seriesIt != data.Json().end() && seriesIt->is_array() && !seriesIt->empty())
        {
            std::vector<MAGEntry> episodes;

            episodes.reserve(seriesIt->size());

            for (const auto& value : *seriesIt)
            {
                MAGEntry entry;

                if (value.is_object())
                {
                    // Already a provider episode object: keep it unchanged.
                    entry.Info = value;
                }
                else
                {
                    std::string episodeNumber;

                    if (value.is_string())
                    {
                        episodeNumber = value.get<std::string>();
                    }
                    else if (value.is_number_integer())
                    {
                        episodeNumber = std::to_string(value.get<std::int64_t>());
                    }
                    else if (value.is_number_unsigned())
                    {
                        episodeNumber = std::to_string(value.get<std::uint64_t>());
                    }

                    if (episodeNumber.empty())
                        continue;

                    // The portal supplied only a number, so create the provider
                    // episode command representation needed by create_link.
                    entry.Info =
                    {
                        {
                            "id",
                            std::format("{}:{}", seasonId, episodeNumber)
                        },
                        {
                            "name",
                            std::format("Episode {}", episodeNumber)
                        },
                        {
                            "episode_number",
                            episodeNumber
                        },
                        {
                            "series_number",
                            episodeNumber
                        },
                        {
                            "cmd",
                            data.Value<std::string>("cmd", "")
                        }
                    };
                }

                episodes.emplace_back(std::move(entry));
            }

            return BuildEpisodes(episodes, folder.Id, result, m_Ids);
        }

        if (seriesId.empty())
            return false;

        const auto response = m_Api.GetEpisodes(seriesId, seasonId);

        if (!response || !response->is_array())
        {
            return false;
        }

        return BuildEpisodes(m_Parser.Parse(*response), folder.Id, result, m_Ids);
    }

    bool MAGProvider::LoadVodSeasons(const Folder& folder, ProviderResult& result)
    {
        if (!folder.ProviderData)
            return false;

        const auto& data = *folder.ProviderData;

        auto seriesId = data.Value<std::string>("id", "");

        if (seriesId.empty())
        {
            seriesId = data.Value<std::string>("movie_id", "");
        }

        if (seriesId.empty())
        {
            seriesId = data.Value<std::string>("video_id", "");
        }

        if (seriesId.empty())
            return false;

        const auto response = m_Api.GetVodSeasons(seriesId);

        if (!response || !response->is_array())
        {
            return false;
        }

        return BuildVodSeasons(m_Parser.Parse(*response), seriesId, folder.Id, result, m_Ids);
    }

    bool MAGProvider::LoadVodEpisodes(const Folder& folder, ProviderResult& result)
    {
        if (!folder.ProviderData)
            return false;

        const auto& data = *folder.ProviderData;

        const auto seasonId = data.Value<std::string>("id", "");
        const auto videoId = data.Value<std::string>("video_id", "");

        if (seasonId.empty() || videoId.empty())
        {
            return false;
        }

        const auto response = m_Api.GetVodEpisodes(videoId, seasonId);

        if (!response || !response->is_array())
        {
            return false;
        }

        return BuildVodEpisodes(m_Parser.Parse(*response), videoId, folder.Id, result, m_Ids);
    }

    bool MAGProvider::BuildLiveLibrary(
        const std::vector<MAGEntry>& categories,
        const std::vector<MAGEntry>& streams,
        ObjectId root,
        ProviderResult& result,
        ObjectIdGenerator& ids)
    {
        if (categories.empty() && streams.empty())
            return false;
        
        std::unordered_map<std::string, ObjectId> folders;

        ObjectId allFolderId = RootObjectId;
        ObjectId otherFolderId = RootObjectId;

        // Real MAG Live categories are created as lazy folders.
        // The All category is the exception because get_all_channels
        // provides its initial contents.
        for (const auto& entry : categories)
        {
            auto data = std::make_unique<ProviderData>();

            data->Json() = entry.Info;

            const auto categoryId = data->Value<std::string>("id", "");

            if (categoryId.empty() || folders.contains(categoryId))
            {
                continue;
            }

            auto name = data->Value<std::string>("title", "");

            if (name.empty())
            {
                name = data->Value<std::string>("name", "");
            }

            if (name.empty())
                continue;

            const auto alias = data->Value<std::string>("alias", "");

            const bool isAllCategory = categoryId == "*" || EqualsIgnoreCase(name, "all") || EqualsIgnoreCase(alias, "all");

            auto folder = result.Add<Folder>();

            folder->Id = ids.Next();
            folder->ParentId = root;
            folder->Name = std::move(name);
            folder->Type = FolderType::Category;
            folder->Category = CategoryType::Live;
            folder->ChildrenLoaded = isAllCategory && !streams.empty();
            folder->ChildrenLoading = false;
            folder->ProviderData = std::move(data);
            folders.emplace(categoryId, folder->Id);

            if (isAllCategory)
                allFolderId = folder->Id;
        }

        // Some portals do not list an All category in get_categories.
        // Create the same synthetic All folder so get_all_channels can
        // still be used as the initial live search/index source.
        if (allFolderId == RootObjectId)
        {
            auto data = std::make_unique<ProviderData>();

            data->Json() = {
                { "id", "*" },
                { "title", "All" }
            };

            auto folder = result.Add<Folder>();

            folder->Id = ids.Next();
            folder->ParentId = root;
            folder->Name = "All";
            folder->Type = FolderType::Category;
            folder->Category = CategoryType::Live;
            folder->ChildrenLoaded = !streams.empty();
            folder->ChildrenLoading = false;
            folder->ProviderData = std::move(data);
            allFolderId = folder->Id;

            folders.emplace("*", allFolderId);
        }

        const auto addMedia = [&](const MAGEntry& entry, ObjectId parentId)
        {
            auto data = std::make_unique<ProviderData>();

            data->Json() = entry.Info;

            auto name = data->Value<std::string>("name", "");

            if (name.empty())
            {
                name = data->Value<std::string>("title", "");
            }

            auto media = result.Add<Media>();

            media->Id = ids.Next();
            media->ParentId = parentId;
            media->Name = name.empty() ? "Unnamed" : std::move(name);
            media->Provider = ProviderType::MAG;
            media->Type = MediaType::Live;
            media->Logo = BuildLogoUrl(m_Profile.Portal, data->Value<std::string>("logo", ""));

            if (media->Logo.empty())
            {
                media->Logo = data->Value<std::string>("screenshot_uri", "");
            }

            if (media->Logo.empty())
            {
                media->Logo = data->Value<std::string>("pic", "");
            }

            media->Description = data->Value<std::string>("description", "");
            media->ProviderData = std::move(data);
        };

        // get_all_channels is the source for All. It is also used to find
        // channels whose category is missing, invalid, or not present in
        // get_live_categories; those channels are additionally kept in the
        // synthetic Other folder.
        for (const auto& entry : streams)
        {
            addMedia(entry, allFolderId);

            auto data = std::make_unique<ProviderData>();

            data->Json() = entry.Info;

            const auto categoryId = LiveCategoryId(*data);

            if (!categoryId.empty() && folders.contains(categoryId))
            {
                continue;
            }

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

                // Synthetic MeowTV folder. It intentionally has no
                // ProviderData because it does not map to a provider
                // category and must not trigger a category API request.
                otherFolderId = folder->Id;
            }

            addMedia(entry, otherFolderId);
        }

        return true;
    }

    bool MAGProvider::BuildVodLibrary(
        const std::vector<MAGEntry>& categories,
        ObjectId root,
        ProviderResult& result,
        ObjectIdGenerator& ids)
    {
        if (categories.empty())
            return false;

        // MAG does not provide one endpoint that returns every VOD
        // item, so only create the category folders here.
        for (const auto& entry : categories)
        {
            auto data = std::make_unique<ProviderData>();

            data->Json() = entry.Info;

            const auto categoryId = data->Value<std::string>("id", "");

            if (categoryId.empty())
                continue;

            auto name = data->Value<std::string>("title", "");

            if (name.empty())
            {
                name = data->Value<std::string>("name", "");
            }

            if (name.empty())
                continue;

            auto folder = result.Add<Folder>();

            folder->Id = ids.Next();
            folder->ParentId = root;
            folder->Name = std::move(name);
            folder->Type = FolderType::Category;
            folder->Category = CategoryType::Vod;
            folder->ChildrenLoaded = false;
            folder->ChildrenLoading = false;
            folder->ProviderData = std::move(data);
        }

        return true;
    }

    bool MAGProvider::BuildSeriesLibrary(
        const std::vector<MAGEntry>& categories,
        ObjectId root,
        ProviderResult& result,
        ObjectIdGenerator& ids)
    {
        if (categories.empty())
            return false;

        // MAG does not provide one endpoint that returns every Series
        // item, so only create the category folders here.
        for (const auto& entry : categories)
        {
            auto data = std::make_unique<ProviderData>();

            data->Json() = entry.Info;

            const auto categoryId = data->Value<std::string>("id", "");

            if (categoryId.empty())
                continue;

            auto name = data->Value<std::string>("title", "");

            if (name.empty())
            {
                name = data->Value<std::string>("name", "");
            }

            if (name.empty())
                continue;

            auto folder = result.Add<Folder>();

            folder->Id = ids.Next();
            folder->ParentId = root;
            folder->Name = std::move(name);
            folder->Type = FolderType::Category;
            folder->Category = CategoryType::Series;
            folder->ChildrenLoaded = false;
            folder->ChildrenLoading = false;

            folder->ProviderData = std::move(data);
        }

        return true;
    }

    bool MAGProvider::BuildSeasons(
        const std::vector<MAGEntry>& entries,
        ObjectId parentId,
        ProviderResult& result,
        ObjectIdGenerator& ids)
    {
        for (const auto& entry : entries)
        {
            auto data = std::make_unique<ProviderData>();
            data->Json() = entry.Info;

            const auto isSeason = data->Value<std::string>("is_season", "");

            if (!isSeason.empty() && isSeason != "1" && isSeason != "true" && isSeason != "True")
            {
                continue;
            }

            auto name = data->Value<std::string>("name", "");

            if (name.empty())
                name = data->Value<std::string>("title", "");

            if (name.empty())
            {
                auto number = data->Value<std::string>("season_number", "");

                if (number.empty())
                    number = data->Value<std::string>("series_number", "");

                if (number.empty())
                    number = data->Value<std::string>("id", "");

                name = number.empty()
                    ? "Season"
                    : std::format("Season {}", number);
            }

            auto folder = result.Add<Folder>();

            folder->Id = ids.Next();
            folder->ParentId = parentId;
            folder->Name = std::move(name);

            folder->Logo = BuildPosterUrl(m_Profile.Portal, data->Value<std::string>("screenshot_uri", ""));

            if (folder->Logo.empty())
                folder->Logo = data->Value<std::string>("cover", "");

            if (folder->Logo.empty())
                folder->Logo = data->Value<std::string>("pic", "");

            folder->Type = FolderType::Season;
            folder->Category = CategoryType::Series;
            folder->ChildrenLoaded = false;
            folder->ChildrenLoading = false;
            folder->ProviderData = std::move(data);
        }

        return true;
    }

    bool MAGProvider::BuildEpisodes(
        const std::vector<MAGEntry>& entries,
        ObjectId parentId,
        ProviderResult& result,
        ObjectIdGenerator& ids)
    {
        for (const auto& entry : entries)
        {
            auto data = std::make_unique<ProviderData>();
            data->Json() = entry.Info;

            auto episodeNumber = data->Value<std::string>("episode_number", "");

            if (episodeNumber.empty())
                episodeNumber = data->Value<std::string>("series_number", "");

            if (episodeNumber.empty())
                episodeNumber = data->Value<std::string>("number", "");

            auto name = data->Value<std::string>("name", "");

            if (name.empty())
                name = data->Value<std::string>("title", "");

            if (name.empty())
            {
                name = episodeNumber.empty() ? "Episode" : std::format("Episode {}", episodeNumber);
            }

            auto episode = result.Add<Media>();

            episode->Id = ids.Next();
            episode->ParentId = parentId;
            episode->Name = std::move(name);
            episode->Provider = ProviderType::MAG;
            episode->Type = MediaType::Episode;

            episode->Logo = BuildPosterUrl(m_Profile.Portal, data->Value<std::string>("screenshot_uri", ""));

            if (episode->Logo.empty())
                episode->Logo = data->Value<std::string>("cover", "");

            if (episode->Logo.empty())
                episode->Logo = data->Value<std::string>("pic", "");

            episode->Description = data->Value<std::string>("description", "");
            episode->ProviderData = std::move(data);
        }

        return true;
    }

    bool MAGProvider::BuildVodItems(
        const std::vector<MAGEntry>& entries,
        ObjectId parentId,
        ProviderResult& result,
        ObjectIdGenerator& ids)
    {
        for (const auto& entry : entries)
        {
            auto itemData = std::make_unique<ProviderData>();

            itemData->Json() = entry.Info;

            auto name = itemData->Value<std::string>("name", "");

            if (name.empty())
            {
                name = itemData->Value<std::string>("title", "");
            }

            const auto isSeriesValue = itemData->Value<std::string>("is_series", "0");
            const auto hasFilesValue = itemData->Value<std::string>("has_files", "0");
            const bool isSeries = ParseBoolean(isSeriesValue);
            const int hasFiles = ParseInteger(hasFilesValue);

            const bool vodSeries = isSeries && hasFiles > 0;

            if (vodSeries)
            {
                auto seriesFolder = result.Add<Folder>();

                seriesFolder->Id = ids.Next();
                seriesFolder->ParentId = parentId;
                seriesFolder->Name = name.empty() ? "Unnamed Series" : std::move(name);
                seriesFolder->Logo = BuildPosterUrl(m_Profile.Portal, itemData->Value<std::string>("screenshot_uri", ""));

                if (seriesFolder->Logo.empty())
                {
                    seriesFolder->Logo = itemData->Value<std::string>("cover", "");
                }

                if (seriesFolder->Logo.empty())
                {
                    seriesFolder->Logo = itemData->Value<std::string>("pic", "");
                }

                seriesFolder->Type = FolderType::VodSeries;
                seriesFolder->Category = CategoryType::Vod;
                seriesFolder->ChildrenLoaded = false;
                seriesFolder->ChildrenLoading = false;
                seriesFolder->ProviderData = std::move(itemData);

                continue;
            }

            auto media = result.Add<Media>();

            media->Id = ids.Next();
            media->ParentId = parentId;
            media->Name = name.empty() ? "Unnamed" : std::move(name);
            media->Provider = ProviderType::MAG;
            media->Type = MediaType::Movie;
            media->Logo = BuildPosterUrl(m_Profile.Portal, itemData->Value<std::string>("screenshot_uri", ""));

            if (media->Logo.empty())
            {
                media->Logo = itemData->Value<std::string>("logo", "");
            }

            if (media->Logo.empty())
            {
                media->Logo = itemData->Value<std::string>("pic", "");
            }

            media->Description = itemData->Value<std::string>("description", "");
            media->DetailsLoaded = false;
            media->DetailsLoading = false;
            media->ProviderData = std::move(itemData);
        }

        return !entries.empty();
    }

    bool MAGProvider::BuildSeriesItems(
        const std::vector<MAGEntry>& entries,
        ObjectId parentId,
        ProviderResult& result,
        ObjectIdGenerator& ids)
    {
        for (const auto& entry : entries)
        {
            auto seriesData = std::make_unique<ProviderData>();

            seriesData->Json() = entry.Info;

            auto name = seriesData->Value<std::string>("name", "");

            if (name.empty())
            {
                name = seriesData->Value<std::string>("title", "");
            }

            auto seriesFolder = result.Add<Folder>();

            seriesFolder->Id = ids.Next();
            seriesFolder->ParentId = parentId;
            seriesFolder->Name = name.empty() ? "Unnamed Series" : std::move(name);
            seriesFolder->Logo = BuildPosterUrl(m_Profile.Portal, seriesData->Value<std::string>("screenshot_uri", ""));

            if (seriesFolder->Logo.empty())
            {
                seriesFolder->Logo = seriesData->Value<std::string>("cover", "");
            }

            if (seriesFolder->Logo.empty())
            {
                seriesFolder->Logo = seriesData->Value<std::string>("pic", "");
            }

            seriesFolder->Type = FolderType::Series;
            seriesFolder->Category = CategoryType::Series;
            seriesFolder->ChildrenLoaded = false;
            seriesFolder->ChildrenLoading = false;
            seriesFolder->ProviderData = std::move(seriesData);
        }

        return !entries.empty();
    }

    bool MAGProvider::BuildVodSeasons(
        const std::vector<MAGEntry>& entries,
        std::string_view seriesId,
        ObjectId parentId,
        ProviderResult& result,
        ObjectIdGenerator& ids)
    {
        if (seriesId.empty())
            return false;

        for (const auto& entry : entries)
        {
            auto data = std::make_unique<ProviderData>();

            data->Json() = entry.Info;

            const auto isSeasonText = data->Value<std::string>("is_season", "false");
            const bool isSeason = isSeasonText == "1" || isSeasonText == "true" || isSeasonText == "True";

            // This response is expected to contain season descriptors.
            // Do not turn unexpected rows into playable media.
            if (!isSeason)
                continue;

            const auto seasonId = data->Value<std::string>("id", "");
            const auto videoId = data->Value<std::string>("video_id", "");

            if (seasonId.empty())
            {
                continue;
            }

            if (videoId.empty())
            {
                data->Set("video_id", std::string(seriesId));
            }

            auto name = data->Value<std::string>("name", "");
            auto seasonName = data->Value<std::string>("season_name", "");

            if (!name.empty() && !seasonName.empty())
            {
                name = std::format("{}: {}", name, seasonName);
            }
            else if (name.empty() && !seasonName.empty())
            {
                name = seasonName;
            }

            if (name.empty())
            {
                const auto seasonNumber = data->Value<std::string>("season_number", "");

                name = seasonNumber.empty() ? "Season" : std::format("Season {}", seasonNumber);
            }

            auto folder = result.Add<Folder>();

            folder->Id = ids.Next();
            folder->ParentId = parentId;
            folder->Name = std::move(name);
            folder->Logo = BuildPosterUrl(m_Profile.Portal, data->Value<std::string>("screenshot_uri", ""));
            folder->Type = FolderType::VodSeason;
            folder->Category = CategoryType::Vod;
            folder->ChildrenLoaded = false;
            folder->ChildrenLoading = false;
            folder->ProviderData = std::move(data);
        }

        return true;
    }

    bool MAGProvider::BuildVodEpisodes(
        const std::vector<MAGEntry>& entries,
        std::string_view videoId,
        ObjectId parentId,
        ProviderResult& result,
        ObjectIdGenerator& ids)
    {
        if (videoId.empty())
            return false;

        std::size_t index = 1;

        for (const auto& entry : entries)
        {
            auto data = std::make_unique<ProviderData>();

            data->Json() = entry.Info;

            const auto isEpisodeText = data->Value<std::string>("is_episode", "false");

            if (!ParseBoolean(isEpisodeText))
                continue;

            const auto episodeId = data->Value<std::string>("id", "");
            const auto seasonId = data->Value<std::string>("season_id", "");

            if (episodeId.empty() || seasonId.empty())
            {
                continue;
            }

            // Keep the episode's own video_id when supplied.
            // Otherwise copy it from the parent season folder.
            const auto episodeVideoId = data->Value<std::string>("video_id", "");

            if (episodeVideoId.empty())
            {
                data->Set("video_id", std::string(videoId));
            }

            auto name = data->Value<std::string>("name", "");

            if (name.empty())
            {
                const auto episodeNumber = data->Value<std::string>("series_number", "");

                name = episodeNumber.empty() ? std::format("Episode {}", index) : std::format("Episode {}", episodeNumber);
            }

            auto episode = result.Add<Media>();

            episode->Id = ids.Next();
            episode->ParentId = parentId;
            episode->Name = std::move(name);
            episode->Provider = ProviderType::MAG;
            episode->Type = MediaType::VodEpisode;
            episode->Logo = BuildPosterUrl(m_Profile.Portal, data->Value<std::string>("screenshot_uri", ""));

            if (episode->Logo.empty())
            {
                episode->Logo = data->Value<std::string>("cover", "");
            }

            if (episode->Logo.empty())
            {
                episode->Logo = data->Value<std::string>("pic", "");
            }

            episode->Description = data->Value<std::string>("description", "");
            episode->ProviderData = std::move(data);

            ++index;
        }

        return true;
    }

    std::string MAGProvider::BuildPlaybackUrl(const Media& media)
    {
        if (!media.ProviderData)
            return {};

        const auto& data = *media.ProviderData;
        auto command = data.Value<std::string>("cmd", "");

        if (command.empty())
        {
            command = data.Value<std::string>("url", "");
        }

        const auto parseInteger = [](std::string_view value) ->
            std::optional<std::int64_t>
            {
                if (value.empty())
                    return std::nullopt;

                std::int64_t result = 0;

                const auto [pointer, error] = std::from_chars(value.data(), value.data() + value.size(), result);

                if (error != std::errc{} || pointer != value.data() + value.size())
                {
                    return std::nullopt;
                }

                return result;
            };

        switch (media.Type)
        {
        case MediaType::Live:
            if (command.empty())
            {
                const auto id = data.Value<std::string>("id", "");

                if (id.empty())
                    return {};

                command = std::format("ffmpeg http://localhost/ch/{}_", id);
            }

            return m_Api.CreateLink("itv", command);

        //case MediaType::Movie:
        //    if (command.empty())
        //    {
        //        const auto id = data.Value<std::string>("id", "");

        //        if (id.empty())
        //            return {};

        //        const nlohmann::ordered_json payload = {
        //            { "type", "movie" },
        //            { "stream_id", id },
        //            { "stream_source", nullptr },
        //            { "target_container", R"(["mkv"])" }};

        //        command = Base64::Encode(payload.dump());
        //    }

        //    return m_Api.CreateLink("vod", command);

        case MediaType::Movie:
        {
            const auto movieId = data.Value<std::string>("id", "");
            const auto hasFilesText = data.Value<std::string>("has_files", "0");
            const auto parsedHasFiles = parseInteger(hasFilesText);
            const bool hasFiles = parsedHasFiles.has_value() && *parsedHasFiles > 0;

            /*
                This entry is a VOD container rather than the
                actual file.
                
                First request:
                
                type=vod
                action=get_ordered_list
                movie_id=<movieId>
                
                Then CreateVodFileLink() uses the returned file's
                cmd/url or /media/file_<id>.mpg.
            */
            if (hasFiles && !movieId.empty())
            {
                auto link = m_Api.CreateVodFileLink(movieId);

                if (!link.empty())
                    return link;
            }

            // Compatibility fallback for portals where the original movie cmd is
            // directly usable or where get_ordered_list does not expose file entries.
            if (!command.empty())
            {
                return m_Api.CreateLink("vod", command);
            }

            if (movieId.empty())
                return {};

            const nlohmann::ordered_json payload = {
                { "type", "movie" },
                { "stream_id", movieId },
                { "stream_source", nullptr },
                { "target_container", R"(["mkv"])" }
            };

            return m_Api.CreateLink("vod", Base64::Encode(payload.dump()));
        }

        case MediaType::Episode:
        {
            // A normal Series API episode commonly has an ID:
            // <series-id>:<season-number>:<episode-number>
            const auto id = data.Value<std::string>("id", "");
            auto seriesId = data.Value<std::string>("movie_id", "");

            if (seriesId.empty())
            {
                seriesId = data.Value<std::string>("series_id", "");
            }

            auto seasonNumber = data.Value<std::string>("season_number", "");
            auto episodeNumber = data.Value<std::string>("episode_number", "");

            if (episodeNumber.empty())
            {
                episodeNumber = data.Value<std::string>("series_number", "");
            }

            // Fill missing values from the compound ID.
            if (!id.empty())
            {
                const auto firstSeparator = id.find(':');

                if (firstSeparator != std::string::npos)
                {
                    const auto secondSeparator = id.find(':', firstSeparator + 1);

                    if (secondSeparator != std::string::npos)
                    {
                        if (seriesId.empty())
                        {
                            seriesId = id.substr(0, firstSeparator);
                        }

                        if (seasonNumber.empty())
                        {
                            seasonNumber = id.substr(firstSeparator + 1, secondSeparator - firstSeparator - 1);
                        }

                        if (episodeNumber.empty())
                        {
                            episodeNumber = id.substr(secondSeparator + 1);
                        }
                    }
                }
            }

            if (episodeNumber.empty())
                return {};

            // Some normal series entries already contain the command.
            // The episode number must still be supplied through the series=create_link parameter.
            if (!command.empty())
            {
                return m_Api.CreateLink("vod", command, episodeNumber);
            }

            if (seriesId.empty() || seasonNumber.empty())
            {
                return {};
            }

            const auto parsedSeriesId = parseInteger(seriesId);
            const auto parsedSeasonNumber = parseInteger(seasonNumber);

            if (!parsedSeriesId || !parsedSeasonNumber)
            {
                return {};
            }

            const nlohmann::ordered_json payload = {
                {
                    "series_id",
                    *parsedSeriesId
                },
                {
                    "season_num",
                    *parsedSeasonNumber
                },
                {
                    "type",
                    "series"
                }
            };

            command = Base64::Encode(payload.dump());

            return m_Api.CreateLink("vod", command, episodeNumber);
        }

        case MediaType::VodEpisode:
        {
            const auto videoId = data.Value<std::string>("video_id", "");
            const auto seasonId = data.Value<std::string>("season_id", "");
            const auto episodeId = data.Value<std::string>("id", "");

            if (videoId.empty() || seasonId.empty() || episodeId.empty())
            {
                return {};
            }

            return m_Api.CreateVodEpisodeLink(videoId, seasonId, episodeId);
        }

        default:
            return {};
        }
    }
}
