#pragma once
#include <cstdint>

namespace MeowTV
{
    using ObjectId = std::uint64_t;
    constexpr ObjectId RootObjectId = 0;

    enum class ProviderType
    {
        M3U,
        Xtream,
        MAG
    };

    enum class CategoryType
    {
        Live,
        Vod,
        Series
    };

    enum class LibraryItemType
    {
        Folder,
        Media
    };

    enum class FolderType
    {
        Category,
        VodSeries,
        VodSeason,
        Series,
        Season
    };

    enum class MediaType
    {
        Live,
        Movie,
        Series,
        Season,
        Episode,
        VodEpisode
    };    
}