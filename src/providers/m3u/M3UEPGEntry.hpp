#pragma once
#include <nlohmann/json.hpp>

namespace MeowTV
{
    struct M3UEPGEntry
    {
        nlohmann::json Info;
    };
}
