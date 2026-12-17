#pragma once
#include "LibraryItem.hpp"

namespace MeowTV
{
    class Media final : public LibraryItem
    {
    public:
        ProviderType Provider{};
        MediaType Type{};

        bool DetailsLoaded = true;
        bool DetailsLoading = false;

        static constexpr LibraryItemType ClassType = LibraryItemType::Media;

        bool IsPlayable() const
        {
            switch (Type)
            {
            case MediaType::Live:
            case MediaType::Movie:
            case MediaType::Episode:
            case MediaType::VodEpisode:
                return true;

            default:
                return false;
            }
        }

        LibraryItemType ItemType() const override
        {
            return ClassType;
        }
    };
}