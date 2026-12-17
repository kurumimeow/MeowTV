#pragma once
#include "M3UApi.hpp"
#include "M3UParser.hpp"
#include "../base/IProvider.hpp"
#include "../../result/ProviderResult.hpp"
#include "../../media/Folder.hpp"
#include <string>
#include <unordered_set>

namespace MeowTV
{
    class M3UProfile;

    class M3UProvider final : public IProvider
    {
    public:
        explicit M3UProvider(const M3UProfile& profile);
        bool Load(ProviderResult& result) override;
        bool LoadChildren(const Folder& folder, ProviderResult& result) override;
        bool LoadEPG(EPGModel& result) override;
		bool LoadDetails(const ProviderData& data, ProviderData& result) override;
        std::string BuildPlaybackUrl(const Media& media) override;

    private:
        bool BuildLibrary(const std::vector<M3UEntry>& entries, ProviderResult& result) const;

    private:
        M3UApi m_Api;
        M3UParser m_Parser;
        std::unordered_set<std::string> m_EPGChannelIds;
    };
}