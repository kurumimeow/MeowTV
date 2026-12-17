#pragma once
#include "MAGEntry.hpp"
#include <nlohmann/json.hpp>
#include <vector>

namespace MeowTV
{
    class MAGParser
    {
    public:
        std::vector<MAGEntry> Parse(const nlohmann::json& json) const;
    };
}