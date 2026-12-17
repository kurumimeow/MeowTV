#pragma once
#include <string>
#include <string_view>

namespace MeowTV
{
    struct MediaContext
    {
        std::string Series;
        std::string Season;
        std::string Media;

        std::string SearchName() const
        {
            return Join(" ");
        }

        std::string DisplayName() const
        {
            return Join(" | ");
        }

        std::string DisplayPath() const
        {
            return Join(" > ");
        }

    private:
        std::string Join(std::string_view separator) const
        {
            std::string result;

            const auto append =
                [&result, separator](const std::string& value)
                {
                    if (value.empty())
                        return;

                    if (!result.empty())
                        result += separator;

                    result += value;
                };

            append(Series);
            append(Season);
            append(Media);

            return result;
        }
    };
}
