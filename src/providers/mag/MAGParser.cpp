#include "MAGParser.hpp"

namespace MeowTV
{
    std::vector<MAGEntry> MAGParser::Parse(const nlohmann::json& json) const
    {
        std::vector<MAGEntry> entries;

        if (!json.is_array())
            return entries;

        entries.reserve(json.size());

        for (const auto& item : json)
        {
            if (!item.is_object())
                continue;

            MAGEntry entry;
            entry.Info = item;

            entries.emplace_back(std::move(entry));
        }

        return entries;
    }
}