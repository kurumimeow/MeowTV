#pragma once
#include <nlohmann/json.hpp>

namespace MeowTV
{
    struct XtreamEPGEntry
    {
        nlohmann::json Info;
    };
}
