#pragma once
#include <nlohmann/json.hpp>

namespace MeowTV
{
    struct XtreamEntry
    {
        nlohmann::json Info;
    };
}