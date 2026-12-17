#pragma once
#include <string>

namespace MeowTV::Views
{
    struct ItemDetails
    {
        std::string poster_url;
        std::string name;
        std::string year;
        std::string duration;
        std::string rating;
        std::string age_rating;
        std::string episode_count;
        std::string description;
        std::string genre;
        std::string release_date;
        std::string actor;
        std::string director;
    };
}
