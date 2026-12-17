#include "M3UProvider.hpp"
#include "../../epg/EPGModel.hpp"
#include "../../epg/EPGProgram.hpp"
#include "../../utils/Base64.hpp"
#include "../../media/Folder.hpp"
#include "../../media/Media.hpp"
#include "../../profiles/Profile.hpp"
#include "../../utils/ObjectIdGenerator.hpp"
#include "../data/ProviderData.hpp"
#include "M3UParser.hpp"
#include <iostream>
#include <utility>

namespace MeowTV
{
    M3UProvider::M3UProvider(const M3UProfile& profile) :
        m_Api(profile)
    {
    }

    bool M3UProvider::Load(ProviderResult& result)
    {
        result.Clear();
        m_EPGChannelIds.clear();

        const auto playlist = m_Api.GetPlaylist();

        if (!playlist)
        {
            std::cout
                << "Failed to download playlist\n";

            return false;
        }

        const auto entries = m_Parser.Parse(*playlist);

        if (entries.empty())
        {
            std::cout
                << "The playlist was downloaded, "
                "but no entries were parsed\n";

            return false;
        }

        for (const auto& entry : entries)
        {
            if (!entry.Info.is_object())
                continue;

            const auto it = entry.Info.find("tvg-id");
            if (it != entry.Info.end() && it->is_string())
            {
                const auto& channelId = it->get_ref<const std::string&>();
                if (!channelId.empty())
                    m_EPGChannelIds.emplace(channelId);
            }
        }

        return BuildLibrary(entries, result);
    }

    bool M3UProvider::LoadChildren(const Folder& folder, ProviderResult& result)
    {
        return false;
    }

    bool M3UProvider::LoadDetails(const ProviderData& data, ProviderData& result)
    {
        return false;
    }

    bool M3UProvider::LoadEPG(EPGModel& result)
    {
        result.Clear();

        if (m_EPGChannelIds.empty())
            return false;

        const auto xmltv = m_Api.GetXMLTV();
        if (!xmltv)
            return false;

        // Match XMLTV programme channel IDs against the playlist's tvg-id values.
        const auto entriesByChannel =
            m_Parser.ParseXMLTV(*xmltv, m_EPGChannelIds);

        bool added = false;
        for (const auto& [channelId, entries] : entriesByChannel)
        {
            for (const auto& entry : entries)
            {
                if (!entry.Info.is_object())
                    continue;

                auto data = std::make_unique<ProviderData>();
                data->Json() = entry.Info;

                const auto start = data->Value<std::int64_t>("start_timestamp", 0);
                const auto stop = data->Value<std::int64_t>("stop_timestamp", 0);
                if (start <= 0 || stop <= start)
                    continue;

                auto program = std::make_shared<EPGProgram>();
                program->Id = data->Value<std::string>("id", "");

                auto title = data->Value<std::string>("title", "");
                auto description = data->Value<std::string>("description", "");
                if (auto decoded = Base64::Decode(title))
                    title = std::move(*decoded);
                if (auto decoded = Base64::Decode(description))
                    description = std::move(*decoded);

                program->Name = std::move(title);
                program->Description = std::move(description);
                program->StartTimestamp = start;
                program->StopTimestamp = stop;
                program->EPGData = std::move(data);

                result.Add(channelId, std::move(program));
                added = true;
            }
        }

        return added;
    }

    bool M3UProvider::BuildLibrary(const std::vector<M3UEntry>& entries, ProviderResult& result) const
    {
        ObjectIdGenerator ids;

        std::unordered_map<std::string, ObjectId> categories;

        for (const auto& entry : entries)
        {
            auto data = std::make_unique<ProviderData>();
            data->Json() = entry.Info;

            auto category = data->Value<std::string>("group-title", "");

            if (category.empty())
                category = "Other";

            ObjectId parentId;

            auto it = categories.find(category);

            if (it == categories.end())
            {
                auto folder = result.Add<Folder>();

                folder->Id = ids.Next();
                folder->ParentId = RootObjectId;
                folder->Name = category;
                folder->Type = FolderType::Category;

                auto folderData = std::make_unique<ProviderData>();

                folderData->Json()["category_name"] = category;
                folderData->Json()["parent_id"] = "0";

                folder->ProviderData = std::move(folderData);

                parentId = folder->Id;

                categories.emplace(category, parentId);
            }
            else
            {
                parentId = it->second;
            }

            auto media = result.Add<Media>();

            media->Id = ids.Next();
            media->ParentId = parentId;
            media->Name = data->Value<std::string>("name", {});
            media->Logo = data->Value<std::string>("tvg-logo", {});
            media->Provider = ProviderType::M3U;
            media->Type = MediaType::Live;
            media->ProviderData = std::move(data);
        }

        return true;
    }

    std::string M3UProvider::BuildPlaybackUrl(const Media& media)
    {
        if (!media.ProviderData)
            return {};

        return media.ProviderData->Value<std::string>("url", {});
    }
}
