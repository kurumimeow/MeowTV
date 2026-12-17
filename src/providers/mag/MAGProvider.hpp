#pragma once
#include "../../result/ProviderResult.hpp"
#include "../../utils/ObjectIdGenerator.hpp"
#include "../base/IProvider.hpp"
#include "MAGApi.hpp"
#include "MAGEntry.hpp"
#include "MAGEPGEntry.hpp"
#include "MAGParser.hpp"
#include <memory>
#include <string_view>
#include <vector>

namespace MeowTV
{
    class MAGProfile;
    class EPGProgram;

    class MAGProvider final : public IProvider
    {
    public:
        explicit MAGProvider(const MAGProfile& profile);

        bool Load(ProviderResult& result) override;
        bool LoadChildren(const Folder& folder, ProviderResult& result) override;
        bool LoadEPG(EPGModel& result) override;
        bool LoadExtendedEPG(const Media& media, EPGModel& result) override;
        bool Search(std::string_view query, ProviderResult& result) override;
        bool LoadDetails(const ProviderData& data, ProviderData& result) override;
        std::string BuildPlaybackUrl(const Media& media) override;

    private:
        ObjectId CreateSection(
            ProviderResult& result,
            ObjectIdGenerator& ids,
            std::string_view name,
            CategoryType categoryType);

        bool LoadLive(ProviderResult& result, ObjectIdGenerator& ids, ObjectId root);
        bool LoadVod(ProviderResult& result, ObjectIdGenerator& ids, ObjectId root);
        bool LoadSeries(ProviderResult& result, ObjectIdGenerator& ids, ObjectId root);

        bool LoadLiveChildren(const Folder& folder, ProviderResult& result);
        bool LoadVodChildren(const Folder& folder, ProviderResult& result);
        bool LoadSeriesChildren(const Folder& folder, ProviderResult& result);

        static bool BuildEPGProgram(
            const MAGEPGEntry& entry,
            std::shared_ptr<EPGProgram>& program);

        bool LoadSeasons(const Folder& folder, ProviderResult& result);
        bool LoadEpisodes(const Folder& folder, ProviderResult& result);
        bool LoadVodSeasons(const Folder& folder, ProviderResult& result);
        bool LoadVodEpisodes(const Folder& folder, ProviderResult& result);

        bool BuildLiveLibrary(
            const std::vector<MAGEntry>& categories,
            const std::vector<MAGEntry>& streams,
            ObjectId root,
            ProviderResult& result,
            ObjectIdGenerator& ids);

        bool BuildVodLibrary(
            const std::vector<MAGEntry>& categories,
            ObjectId root,
            ProviderResult& result,
            ObjectIdGenerator& ids);

        bool BuildSeriesLibrary(
            const std::vector<MAGEntry>& categories,
            ObjectId root,
            ProviderResult& result,
            ObjectIdGenerator& ids);

        bool BuildVodItems(
            const std::vector<MAGEntry>& entries,
            ObjectId parentId,
            ProviderResult& result,
            ObjectIdGenerator& ids);

        bool BuildSeriesItems(
            const std::vector<MAGEntry>& entries,
            ObjectId parentId,
            ProviderResult& result,
            ObjectIdGenerator& ids);

        bool BuildSeasons(
            const std::vector<MAGEntry>& entries,
            ObjectId parentId,
            ProviderResult& result,
            ObjectIdGenerator& ids);

        bool BuildEpisodes(
            const std::vector<MAGEntry>& entries,
            ObjectId parentId,
            ProviderResult& result,
            ObjectIdGenerator& ids);

        bool BuildVodSeasons(
            const std::vector<MAGEntry>& entries,
            std::string_view seriesId,
            ObjectId parentId,
            ProviderResult& result,
            ObjectIdGenerator& ids);

        bool BuildVodEpisodes(
            const std::vector<MAGEntry>& entries,
            std::string_view videoId,
            ObjectId parentId,
            ProviderResult& result,
            ObjectIdGenerator& ids);

    private:
        const MAGProfile& m_Profile;
        MAGApi m_Api;
        MAGParser m_Parser;
        ObjectIdGenerator m_Ids;
    };
}
