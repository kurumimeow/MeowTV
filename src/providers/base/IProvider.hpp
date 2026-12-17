#pragma once
#include <string>
#include <string_view>
#include "../../result/ProviderResult.hpp"

namespace MeowTV
{
    class Folder;
    class Media;
    class Workspace;
    class EPGModel;

    class IProvider
    {
    public:
        virtual ~IProvider() = default;
        virtual bool Load(ProviderResult& result) = 0;
        virtual bool LoadChildren(const Folder& folder, ProviderResult& result) = 0;
        virtual bool LoadEPG(EPGModel& result)
        {
            (void)result;
            return false;
        }

        virtual bool LoadExtendedEPG(const Media& media, EPGModel& result)
        {
            (void)media;
            (void)result;
            return false;
        }

        virtual bool Search(std::string_view query, ProviderResult& result)
        {
            (void)query;
            result.Clear();
            return false;
        }

        virtual bool LoadDetails(const ProviderData& data, ProviderData& result) = 0;
        virtual std::string BuildPlaybackUrl(const Media& media) = 0;
    };
}