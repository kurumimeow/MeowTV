#pragma once
#include <nlohmann/json.hpp>

namespace MeowTV
{
    struct M3UEntry
    {
        nlohmann::json Info;
    };
}