#pragma once
#include <string_view>

namespace MeowTV::UI
{
    // Scale custom UI dimensions for the viewport currently being drawn.
    float Scale(float value);

    struct TreeRowResult
    {
        bool Clicked = false;
        bool ToggleRequested = false;
        bool DoubleClicked = false;
    };

    bool MenuRow(
        std::string_view text,
        bool selected = false,
        bool enabled = true,
        bool closePopup = true,
        bool showChevron = false);

    bool SelectableRow(
        const void* id,
        std::string_view text,
        bool selected,
        float height = 38.0f,
        float leftPadding = 14.0f,
        float rounding = 8.0f,
        bool showTrailingDot = false);

    TreeRowResult TreeRow(
        const void* id,
        std::string_view text,
        bool selected,
        bool ancestorHighlighted,
        bool expanded,
        int depth,
        float height = 38.0f,
        float rounding = 8.0f);

    bool BackButton();

    class PopupStyle final
    {
    public:
        PopupStyle();
        ~PopupStyle();

        PopupStyle(const PopupStyle&) = delete;
        PopupStyle& operator=(const PopupStyle&) = delete;
        PopupStyle(PopupStyle&&) = delete;
        PopupStyle& operator=(PopupStyle&&) = delete;
    };
}
