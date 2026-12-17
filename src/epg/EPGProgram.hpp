#pragma once
#include "../providers/data/ProviderData.hpp"
#include <cstdint>
#include <memory>
#include <string>

namespace MeowTV
{
    class EPGProgram
    {
    public:
        std::string Id;

        std::string Name;
        std::string Description;

        std::int64_t StartTimestamp = 0;
        std::int64_t StopTimestamp = 0;

        std::unique_ptr<ProviderData> EPGData;
    };
}
