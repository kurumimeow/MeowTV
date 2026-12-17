#include "M3UParser.hpp"
#include <algorithm>
#include <charconv>
#include <cctype>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>

namespace MeowTV
{
    std::vector<M3UEntry> M3UParser::Parse(std::string_view playlist) const
    {
        std::vector<M3UEntry> entries;
        M3UEntry current;

        size_t begin = 0;

        while (begin < playlist.size())
        {
            auto end = playlist.find('\n', begin);

            if (end == std::string_view::npos)
                end = playlist.size();

            auto line = Trim(playlist.substr(begin, end - begin));

            begin = end + 1;

            if (line.empty())
                continue;

            if (StartsWith(line, "#EXTINF"))
            {
                current = {};

                ParseExtInf(line, current);
            }
            else if (line.front() != '#')
            {
                current.Info["url"] = line;

                entries.emplace_back(std::move(current));

                current = {};
            }
        }

        return entries;
    }

    std::string M3UParser::Trim(std::string_view text)
    {
        auto begin = text.find_first_not_of(" \t\r\n");

        if (begin == std::string_view::npos)
            return {};

        auto end = text.find_last_not_of(" \t\r\n");

        return std::string(text.substr(begin, end - begin + 1));
    }

    bool M3UParser::StartsWith(std::string_view text, std::string_view prefix)
    {
        return text.starts_with(prefix);
    }

    void M3UParser::ParseExtInf(std::string_view line, M3UEntry& entry)
    {
        bool insideQuotes = false;
        std::size_t comma = std::string_view::npos;

        for (std::size_t i = 0; i < line.size(); ++i)
        {
            if (line[i] == '"')
            {
                insideQuotes = !insideQuotes;
                continue;
            }

            if (line[i] == ',' && !insideQuotes)
            {
                comma = i;
                break;
            }
        }

        if (comma != std::string_view::npos)
        {
            auto name = Trim(line.substr(comma + 1));

            if (!name.empty())
                entry.Info["name"] = name;

            line = line.substr(0, comma);
        }

        auto pos = line.find(' ');

        if (pos == std::string_view::npos)
            return;

        line = line.substr(pos + 1);

        while (!line.empty())
        {
            auto equal = line.find('=');

            if (equal == std::string_view::npos)
                break;

            auto key = Trim(line.substr(0, equal));

            line.remove_prefix(equal + 1);

            if (line.empty() || line.front() != '"')
                break;

            line.remove_prefix(1);

            auto quote = line.find('"');

            if (quote == std::string_view::npos)
                break;

            entry.Info[key] = std::string(line.substr(0, quote));

            line.remove_prefix(quote + 1);

            auto next = line.find_first_not_of(' ');

            if (next == std::string_view::npos)
                break;

            line.remove_prefix(next);
        }
    }


    namespace
    {
        bool IsNameBoundary(char value)
        {
            return std::isspace(static_cast<unsigned char>(value)) != 0 || value == '>' || value == '/';
        }

        std::size_t FindTag(std::string_view text, std::string_view name, std::size_t from = 0)
        {
            std::string search;
            search.reserve(name.size() + 1);
            search.push_back('<');
            search.append(name);

            auto position = from;
            while ((position = text.find(search, position)) != std::string_view::npos)
            {
                const auto afterName = position + search.size();
                if (afterName < text.size() && IsNameBoundary(text[afterName]))
                    return position;

                position = afterName;
            }

            return std::string_view::npos;
        }

        std::size_t FindTagEnd(std::string_view text, std::size_t tagStart)
        {
            char quote = 0;

            for (std::size_t index = tagStart; index < text.size(); ++index)
            {
                const char value = text[index];
                if (quote != 0)
                {
                    if (value == quote)
                        quote = 0;
                    continue;
                }

                if (value == '\'' || value == '"')
                {
                    quote = value;
                    continue;
                }

                if (value == '>')
                    return index;
            }

            return std::string_view::npos;
        }

        void AppendUtf8(std::string& output, std::uint32_t codePoint)
        {
            if (codePoint <= 0x7F)
            {
                output.push_back(static_cast<char>(codePoint));
            }
            else if (codePoint <= 0x7FF)
            {
                output.push_back(static_cast<char>(0xC0 | (codePoint >> 6)));
                output.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
            }
            else if (codePoint <= 0xFFFF)
            {
                // XML 1.0 does not permit UTF-16 surrogate code points.
                if (codePoint >= 0xD800 && codePoint <= 0xDFFF)
                    return;

                output.push_back(static_cast<char>(0xE0 | (codePoint >> 12)));
                output.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
                output.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
            }
            else if (codePoint <= 0x10FFFF)
            {
                output.push_back(static_cast<char>(0xF0 | (codePoint >> 18)));
                output.push_back(static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F)));
                output.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
                output.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
            }
        }

        bool ParseUnsigned(std::string_view text, std::uint32_t& value, int base = 10)
        {
            if (text.empty())
                return false;

            const auto result = std::from_chars(text.data(), text.data() + text.size(), value, base);

            return result.ec == std::errc{} && result.ptr == text.data() + text.size();
        }

        std::string DecodeXmlEntities(std::string_view text)
        {
            std::string output;
            output.reserve(text.size());

            for (std::size_t index = 0; index < text.size();)
            {
                if (text[index] != '&')
                {
                    output.push_back(text[index++]);
                    continue;
                }

                const auto semicolon = text.find(';', index + 1);
                if (semicolon == std::string_view::npos ||
                    semicolon - index > 16)
                {
                    output.push_back(text[index++]);
                    continue;
                }

                const auto entity = text.substr(index + 1, semicolon - index - 1);
                if (entity == "amp")
                    output.push_back('&');
                else if (entity == "lt")
                    output.push_back('<');
                else if (entity == "gt")
                    output.push_back('>');
                else if (entity == "quot")
                    output.push_back('"');
                else if (entity == "apos")
                    output.push_back('\'');
                else if (!entity.empty() && entity.front() == '#')
                {
                    std::uint32_t codePoint = 0;
                    const bool hexadecimal =
                        entity.size() > 2 &&
                        (entity[1] == 'x' || entity[1] == 'X');
                    const auto digits = entity.substr(hexadecimal ? 2 : 1);
                    if (ParseUnsigned(digits, codePoint, hexadecimal ? 16 : 10))
                        AppendUtf8(output, codePoint);
                    else
                        output.append(text.substr(index, semicolon - index + 1));
                }
                else
                {
                    // Preserve unknown entities instead of silently losing
                    // text from feeds that use a non-standard named entity.
                    output.append(text.substr(index, semicolon - index + 1));
                }

                index = semicolon + 1;
            }

            return output;
        }

        std::string NormalizeXmlWhitespace(std::string_view text)
        {
            std::string decoded = DecodeXmlEntities(text);
            std::string output;
            output.reserve(decoded.size());

            bool pendingSpace = false;
            for (const unsigned char value : decoded)
            {
                if (std::isspace(value) != 0)
                {
                    pendingSpace = !output.empty();
                    continue;
                }

                if (pendingSpace)
                    output.push_back(' ');

                output.push_back(static_cast<char>(value));
                pendingSpace = false;
            }

            return output;
        }

        std::string GetXmlAttribute(std::string_view tag, std::string_view wantedName)
        {
            // 'tag' begins with the element name and excludes '<' and '>'.
            std::size_t index = 0;
            while (index < tag.size() &&
                std::isspace(static_cast<unsigned char>(tag[index])) == 0)
            {
                ++index;
            }

            while (index < tag.size())
            {
                while (index < tag.size() &&
                    (std::isspace(static_cast<unsigned char>(tag[index])) != 0 ||
                        tag[index] == '/'))
                {
                    ++index;
                }

                const auto nameStart = index;
                while (index < tag.size() &&
                    std::isspace(static_cast<unsigned char>(tag[index])) == 0 &&
                    tag[index] != '=' && tag[index] != '/')
                {
                    ++index;
                }

                if (nameStart == index)
                    break;

                const auto name = tag.substr(nameStart, index - nameStart);
                while (index < tag.size() &&
                    std::isspace(static_cast<unsigned char>(tag[index])) != 0)
                {
                    ++index;
                }

                if (index >= tag.size() || tag[index] != '=')
                {
                    while (index < tag.size() && tag[index] != ' ' && tag[index] != '\t')
                        ++index;
                    continue;
                }
                ++index;

                while (index < tag.size() &&
                    std::isspace(static_cast<unsigned char>(tag[index])) != 0)
                {
                    ++index;
                }

                if (index >= tag.size() ||
                    (tag[index] != '\'' && tag[index] != '"'))
                {
                    // XML attribute values must be quoted. Stop parsing this
                    // malformed tag rather than interpreting its value as
                    // another attribute name.
                    return {};
                }

                const char quote = tag[index++];
                const auto valueStart = index;
                const auto valueEnd = tag.find(quote, valueStart);
                if (valueEnd == std::string_view::npos)
                    break;

                if (name == wantedName)
                    return DecodeXmlEntities(tag.substr(valueStart, valueEnd - valueStart));

                index = valueEnd + 1;
            }

            return {};
        }

        std::string GetXmlElementText(std::string_view body, std::string_view elementName)
        {
            const auto tagStart = FindTag(body, elementName);
            if (tagStart == std::string_view::npos)
                return {};

            const auto tagEnd = FindTagEnd(body, tagStart);
            if (tagEnd == std::string_view::npos)
                return {};

            std::string closeTag;
            closeTag.reserve(elementName.size() + 3);
            closeTag.append("</");
            closeTag.append(elementName);

            const auto closeStart = body.find(closeTag, tagEnd + 1);
            if (closeStart == std::string_view::npos)
                return {};

            auto rawText = body.substr(tagEnd + 1, closeStart - tagEnd - 1);

            // XMLTV occasionally wraps element text in CDATA.
            constexpr std::string_view cdataOpen = "<![CDATA[";
            if (rawText.starts_with(cdataOpen))
            {
                rawText.remove_prefix(cdataOpen.size());
                const auto cdataEnd = rawText.find("]]>");
                if (cdataEnd != std::string_view::npos)
                    rawText = rawText.substr(0, cdataEnd);
                return NormalizeXmlWhitespace(rawText);
            }

            return NormalizeXmlWhitespace(rawText);
        }

        std::int64_t DaysFromCivil(int year, unsigned month, unsigned day)
        {
            year -= month <= 2;
            const int era = (year >= 0 ? year : year - 399) / 400;
            const unsigned yearOfEra = static_cast<unsigned>(year - era * 400);
            const int adjustedMonth = static_cast<int>(month) + (month > 2 ? -3 : 9);
            const unsigned dayOfYear = static_cast<unsigned>((153 * adjustedMonth + 2) / 5) + day - 1;
            const unsigned dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear;

            return static_cast<std::int64_t>(era) * 146097 + dayOfEra - 719468;
        }

        bool IsLeapYear(int year)
        {
            return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
        }

        std::optional<std::int64_t> ParseXmlTvTimestamp(std::string_view rawValue)
        {
            while (!rawValue.empty() && std::isspace(static_cast<unsigned char>(rawValue.front())) != 0)
            {
                rawValue.remove_prefix(1);
            }
            while (!rawValue.empty() && std::isspace(static_cast<unsigned char>(rawValue.back())) != 0)
            {
                rawValue.remove_suffix(1);
            }

            if (rawValue.size() < 14)
                return std::nullopt;

            for (std::size_t index = 0; index < 14; ++index)
            {
                if (std::isdigit(static_cast<unsigned char>(rawValue[index])) == 0)
                    return std::nullopt;
            }

            auto parsePart = [&](std::size_t offset, std::size_t length) -> int
            {
                int value = 0;
                for (std::size_t index = offset; index < offset + length; ++index)
                    value = value * 10 + (rawValue[index] - '0');
                return value;
            };

            const int year = parsePart(0, 4);
            const int month = parsePart(4, 2);
            const int day = parsePart(6, 2);
            const int hour = parsePart(8, 2);
            const int minute = parsePart(10, 2);
            const int second = parsePart(12, 2);

            if (year < 1970 || month < 1 || month > 12 || hour > 23 || minute > 59 || second > 60)
            {
                return std::nullopt;
            }

            static constexpr int monthDays[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
            int maximumDay = monthDays[month - 1];
            if (month == 2 && IsLeapYear(year))
                maximumDay = 29;
            if (day < 1 || day > maximumDay)
                return std::nullopt;

            std::int64_t timezoneOffsetSeconds = 0;
            std::size_t offset = 14;
            while (offset < rawValue.size() && std::isspace(static_cast<unsigned char>(rawValue[offset])) != 0)
            {
                ++offset;
            }

            if (offset < rawValue.size() && (rawValue[offset] == '+' || rawValue[offset] == '-'))
            {
                const int sign = rawValue[offset] == '+' ? 1 : -1;
                const auto zone = rawValue.substr(offset + 1);
                if (zone.size() < 4 ||
                    std::isdigit(static_cast<unsigned char>(zone[0])) == 0 ||
                    std::isdigit(static_cast<unsigned char>(zone[1])) == 0 ||
                    std::isdigit(static_cast<unsigned char>(zone[2])) == 0 ||
                    std::isdigit(static_cast<unsigned char>(zone[3])) == 0)
                {
                    return std::nullopt;
                }

                const int zoneHour = (zone[0] - '0') * 10 + zone[1] - '0';
                const int zoneMinute = (zone[2] - '0') * 10 + zone[3] - '0';
                if (zoneHour > 23 || zoneMinute > 59)
                    return std::nullopt;

                timezoneOffsetSeconds = static_cast<std::int64_t>(sign) * (zoneHour * 3600 + zoneMinute * 60);
            }

            const auto localSeconds =
                DaysFromCivil(year, static_cast<unsigned>(month), static_cast<unsigned>(day)) * 86400 +
                hour * 3600 + minute * 60 + std::min(second, 59);

            // XMLTV's signed offset is local time relative to UTC, so subtract
            // it to obtain the Unix timestamp.
            return localSeconds - timezoneOffsetSeconds;
        }

    }

    M3UEPGMap M3UParser::ParseXMLTV(std::string_view xml, const std::unordered_set<std::string>& channelIds) const
    {
        M3UEPGMap result;
        if (xml.empty() || channelIds.empty())
            return result;

        std::size_t cursor = 0;
        while (true)
        {
            const auto programmeStart = FindTag(xml, "programme", cursor);
            if (programmeStart == std::string_view::npos)
                break;

            const auto openEnd = FindTagEnd(xml, programmeStart);
            if (openEnd == std::string_view::npos)
                break;

            const auto tagContents = xml.substr(
                programmeStart + 1,
                openEnd - programmeStart - 1);
            const auto channelId = GetXmlAttribute(tagContents, "channel");

            const auto closeStart = xml.find("</programme", openEnd + 1);
            if (closeStart == std::string_view::npos)
                break;
            const auto closeEnd = FindTagEnd(xml, closeStart);
            if (closeEnd == std::string_view::npos)
                break;

            if (!channelId.empty() && channelIds.contains(channelId))
            {
                const auto startValue = GetXmlAttribute(tagContents, "start");
                const auto stopValue = GetXmlAttribute(tagContents, "stop");
                const auto start = ParseXmlTvTimestamp(startValue);
                const auto stop = ParseXmlTvTimestamp(stopValue);
                if (!start || !stop || *stop <= *start)
                {
                    cursor = closeEnd + 1;
                    continue;
                }

                const auto body = xml.substr(openEnd + 1, closeStart - openEnd - 1);
                M3UEPGEntry entry;
                entry.Info =
                {
                    { "channel_id", channelId },
                    { "start", startValue },
                    { "stop", stopValue },
                    { "start_timestamp", *start },
                    { "stop_timestamp", *stop },
                    { "title", GetXmlElementText(body, "title") },
                    { "description", GetXmlElementText(body, "desc") }
                };

                result[channelId].emplace_back(std::move(entry));
            }

            cursor = closeEnd + 1;
        }

        return result;
    }
}