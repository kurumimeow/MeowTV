#include <filesystem>
#include <imgui.h>
#include <iostream>

namespace MeowTV
{
    ImFont* LoadImGuiFonts(const std::filesystem::path& fontPath, float fontSize)
    {
        ImGuiIO& io = ImGui::GetIO();

        // Build a practical Unicode range for IPTV names. Inter's default
        // Latin range alone does not contain characters such as U+272A (✪).
        ImFontGlyphRangesBuilder rangeBuilder;
        rangeBuilder.AddRanges(io.Fonts->GetGlyphRangesDefault());
        rangeBuilder.AddRanges(io.Fonts->GetGlyphRangesGreek());
        rangeBuilder.AddRanges(io.Fonts->GetGlyphRangesCyrillic());
        rangeBuilder.AddRanges(io.Fonts->GetGlyphRangesVietnamese());

        static constexpr ImWchar extraRanges[] =
        {
            0x0100, 0x024F, // Latin Extended-A/B
            0x2000, 0x206F, // General punctuation
            0x20A0, 0x20CF, // Currency symbols
            0x2100, 0x214F, // Letterlike symbols
            0x2190, 0x21FF, // Arrows
            0x2200, 0x22FF, // Mathematical operators
            0x2300, 0x23FF, // Miscellaneous technical
            0x2460, 0x24FF, // Enclosed alphanumerics
            0x2500, 0x257F, // Box drawing
            0x25A0, 0x25FF, // Geometric shapes
            0x2600, 0x26FF, // Miscellaneous symbols
            0x2700, 0x27BF, // Dingbats
            0x2B00, 0x2BFF, // Miscellaneous symbols and arrows
            0
        };
        rangeBuilder.AddRanges(extraRanges);

        ImVector<ImWchar> glyphRanges;
        rangeBuilder.BuildRanges(&glyphRanges);

        const auto loadPrimaryFont =
            [&](const std::filesystem::path& path) -> ImFont*
            {
                if (!std::filesystem::exists(path))
                    return nullptr;

                ImFontConfig config;
                config.PixelSnapH = true;
                config.OversampleH = 3;
                config.OversampleV = 2;

                return io.Fonts->AddFontFromFileTTF(path.string().c_str(), fontSize, &config, glyphRanges.Data);
            };

        ImFont* defaultFont = nullptr;

        if (!fontPath.empty())
        {
            defaultFont = loadPrimaryFont(fontPath);

            if (defaultFont == nullptr && !std::filesystem::exists(fontPath))
                std::cerr << "ImGui font not found: " << fontPath << '\n';
        }

        if (defaultFont == nullptr)
            defaultFont = loadPrimaryFont("C:/Windows/Fonts/segoeui.ttf");

        if (defaultFont == nullptr)
        {
            ImFontConfig config;
            config.SizePixels = fontSize;
            defaultFont = io.Fonts->AddFontDefault(&config);
        }

        // Inter and Segoe UI do not contain every symbol. Merge Windows'
        // symbol font into the atlas for common IPTV stars/arrows/dingbats.
        const std::filesystem::path symbolFont = "C:/Windows/Fonts/seguisym.ttf";

        if (defaultFont != nullptr && std::filesystem::exists(symbolFont))
        {
            ImFontConfig mergeConfig;
            mergeConfig.MergeMode = true;
            mergeConfig.PixelSnapH = true;
            mergeConfig.GlyphMinAdvanceX = 0.0f;
            mergeConfig.OversampleH = 2;
            mergeConfig.OversampleV = 2;

            io.Fonts->AddFontFromFileTTF(symbolFont.string().c_str(), fontSize, &mergeConfig, glyphRanges.Data);
        }

        io.FontDefault = defaultFont;
        return defaultFont;
    }
}
