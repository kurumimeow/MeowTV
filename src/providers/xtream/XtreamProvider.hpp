#pragma once
#include "../../result/ProviderResult.hpp"
#include "../../utils/ObjectIdGenerator.hpp"
#include "../base/IProvider.hpp"
#include "XtreamApi.hpp"
#include "XtreamEntry.hpp"
#include "XtreamEPGEntry.hpp"
#include "XtreamParser.hpp"
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace MeowTV
{
    class XtreamProfile;
    class EPGProgram;

    class XtreamProvider final : public IProvider
    {
    public:
        explicit XtreamProvider(const XtreamProfile& profile);

        bool Load(ProviderResult& result) override;
        bool LoadEPG(EPGModel& result) override;
        bool LoadExtendedEPG(const Media& media, EPGModel& result) override;
        bool LoadChildren(const Folder& folder, ProviderResult& result) override;
        bool LoadDetails(const ProviderData& data, ProviderData& result) override;
        std::string BuildPlaybackUrl(const Media& media) override;

    private:
        ObjectId CreateSection(ProviderResult& result, ObjectIdGenerator& ids, std::string_view name, CategoryType categoryType);

        bool LoadLive(ProviderResult& result, ObjectIdGenerator& ids, ObjectId root);
        bool LoadVod(ProviderResult& result, ObjectIdGenerator& ids, ObjectId root);
        bool LoadSeries(ProviderResult& result, ObjectIdGenerator& ids, ObjectId root);

        bool LoadLiveChildren(const Folder& folder, ProviderResult& result);
        bool LoadVodChildren(const Folder& folder, ProviderResult& result);
        bool LoadSeriesChildren(const Folder& folder, ProviderResult& result);

        bool BuildLiveLibrary(const std::vector<XtreamEntry>& categories, const std::vector<XtreamEntry>& streams, ObjectId root, ProviderResult& result, ObjectIdGenerator& ids);
        bool BuildVodLibrary(const std::vector<XtreamEntry>& categories, const std::vector<XtreamEntry>& streams, ObjectId root, ProviderResult& result, ObjectIdGenerator& ids);
        bool BuildSeriesLibrary(const std::vector<XtreamEntry>& categories, const std::vector<XtreamEntry>& series, ObjectId root, ProviderResult& result, ObjectIdGenerator& ids);
        bool BuildEPGProgram(const XtreamEPGEntry& entry, std::shared_ptr<EPGProgram>& program) const;

    private:
        const XtreamProfile& m_Profile;
        XtreamApi m_Api;
        XtreamParser m_Parser;
        ObjectIdGenerator m_Ids;
        std::unordered_map<std::string, std::vector<std::string>> m_EPGChannelMap;
    };
}