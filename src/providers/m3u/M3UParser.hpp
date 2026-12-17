#pragma once
#include "M3UEntry.hpp"
#include "M3UEPGEntry.hpp"
#include <string>
#include <string_view>
#include <vector>
#include <unordered_map>
#include <unordered_set>

namespace MeowTV
{
    using M3UEPGMap = std::unordered_map<std::string, std::vector<M3UEPGEntry>>;

    class M3UParser
    {
    public:
        std::vector<M3UEntry> Parse(std::string_view playlist) const;
        M3UEPGMap ParseXMLTV(std::string_view xml, const std::unordered_set<std::string>& channelIds) const;

    private:
        static void ParseExtInf(std::string_view line, M3UEntry& entry);
        static std::string Trim(std::string_view text);
        static bool StartsWith(std::string_view text, std::string_view prefix);
    };
}