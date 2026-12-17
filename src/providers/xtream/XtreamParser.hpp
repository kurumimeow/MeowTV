#pragma once
#include "XtreamEntry.hpp"
#include <nlohmann/json.hpp>
#include "XtreamEPGEntry.hpp"
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace MeowTV
{
    using XtreamEPGMap = std::unordered_map<std::string, std::vector<XtreamEPGEntry>>;

    class XtreamParser
    {
    public:
        std::vector<XtreamEntry> Parse(const nlohmann::json& json) const;

        // Groups normalized XMLTV programme entries by their XMLTV channel ID.
        // XtreamProvider maps those IDs to the matching stream_id values.
        XtreamEPGMap ParseXMLTV(std::string_view xml, const std::unordered_set<std::string>& channelIds) const;
    };
}
