#pragma once
#include <filesystem>

struct ImFont;

namespace MeowTV
{
    ImFont* LoadImGuiFonts(const std::filesystem::path& fontPath, float fontSize);
}
