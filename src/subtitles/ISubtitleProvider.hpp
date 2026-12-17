#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace MeowTV
{
    struct OnlineSubtitleResult
    {
        std::string Id;
        std::string FileName;
        std::string Language;
        std::string Format;
    };

    class ISubtitleProvider
    {
    public:
        virtual ~ISubtitleProvider() = default;

        virtual bool Search(std::string_view query, std::vector<OnlineSubtitleResult>& results, std::string& error) = 0;

        virtual std::vector<std::string> Download(const OnlineSubtitleResult& subtitle, std::string& error) = 0;
    };
}
