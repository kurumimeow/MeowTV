#include "UI.hpp"
#include <imgui.h>
#include <algorithm>
#include <cfloat>
#include <vector>

namespace MeowTV::UI
{
    float Scale(float value)
    {
        if (!ImGui::GetCurrentContext())
            return value;

        const ImGuiIO& io = ImGui::GetIO();
        if (!io.ConfigDpiScaleFonts && !io.ConfigDpiScaleViewports)
            return value;

        const ImGuiViewport* viewport = ImGui::GetWindowViewport();
        if (!viewport)
            viewport = ImGui::GetMainViewport();

        const float dpiScale = viewport && viewport->DpiScale > 0.0f
            ? viewport->DpiScale
            : 1.0f;
        return value * dpiScale;
    }

    namespace
    {
        enum class ChevronDirection
        {
            Left,
            Right,
            Up,
            Down
        };

        ImVec4 MixColor(const ImVec4& from, const ImVec4& to, float amount)
        {
            return ImVec4(
                from.x + (to.x - from.x) * amount,
                from.y + (to.y - from.y) * amount,
                from.z + (to.z - from.z) * amount,
                from.w + (to.w - from.w) * amount);
        }

        ImU32 RowBackgroundColor(
            bool selected,
            bool ancestorHighlighted,
            bool hovered)
        {
            const ImGuiStyle& style = ImGui::GetStyle();

            if (selected)
            {
                return ImGui::GetColorU32(
                    hovered
                        ? style.Colors[ImGuiCol_HeaderActive]
                        : style.Colors[ImGuiCol_Header]);
            }

            if (ancestorHighlighted)
            {
                const float tintAmount = hovered ? 0.52f : 0.34f;
                return ImGui::GetColorU32(MixColor(
                    style.Colors[ImGuiCol_FrameBg],
                    style.Colors[ImGuiCol_Header],
                    tintAmount));
            }

            if (hovered)
                return ImGui::GetColorU32(style.Colors[ImGuiCol_HeaderHovered]);

            return ImGui::GetColorU32(style.Colors[ImGuiCol_FrameBg]);
        }

        void DrawBorder(
            ImDrawList* drawList,
            const ImVec2& min,
            const ImVec2& max,
            float rounding)
        {
            drawList->AddRect(
                min,
                max,
                ImGui::GetColorU32(ImGuiCol_Border),
                rounding,
                0,
                Scale(1.0f));
        }

        void DrawChevron(
            ImDrawList* drawList,
            const ImVec2& center,
            ChevronDirection direction,
            ImU32 color)
        {
            if (!drawList)
                return;

            const float longHalf = Scale(4.0f);
            const float shortHalf = Scale(2.5f);
            const float thickness = Scale(1.35f);

            ImVec2 points[3];

            switch (direction)
            {
            case ChevronDirection::Left:
                points[0] = ImVec2(center.x + shortHalf, center.y - longHalf);
                points[1] = ImVec2(center.x - shortHalf, center.y);
                points[2] = ImVec2(center.x + shortHalf, center.y + longHalf);
                break;

            case ChevronDirection::Right:
                points[0] = ImVec2(center.x - shortHalf, center.y - longHalf);
                points[1] = ImVec2(center.x + shortHalf, center.y);
                points[2] = ImVec2(center.x - shortHalf, center.y + longHalf);
                break;

            case ChevronDirection::Up:
                points[0] = ImVec2(center.x - longHalf, center.y + shortHalf);
                points[1] = ImVec2(center.x, center.y - shortHalf);
                points[2] = ImVec2(center.x + longHalf, center.y + shortHalf);
                break;

            case ChevronDirection::Down:
                points[0] = ImVec2(center.x - longHalf, center.y - shortHalf);
                points[1] = ImVec2(center.x, center.y + shortHalf);
                points[2] = ImVec2(center.x + longHalf, center.y - shortHalf);
                break;
            }

            drawList->AddPolyline(
                points,
                3,
                color,
                ImDrawFlags_None,
                thickness);
        }

        void DrawTextEllipsis(
            ImDrawList* drawList,
            const ImVec2& textPos,
            float maxX,
            ImU32 color,
            std::string_view text)
        {
            if (text.empty() || textPos.x >= maxX)
                return;

            const char* begin = text.data();
            const char* end = begin + text.size();
            const float availableWidth = maxX - textPos.x;

            drawList->PushClipRect(
                ImVec2(textPos.x, -FLT_MAX),
                ImVec2(maxX, FLT_MAX),
                true);

            if (ImGui::CalcTextSize(begin, end).x <= availableWidth)
            {
                drawList->AddText(textPos, color, begin, end);
                drawList->PopClipRect();
                return;
            }

            constexpr std::string_view ellipsis = "...";
            const float ellipsisWidth = ImGui::CalcTextSize(
                ellipsis.data(),
                ellipsis.data() + ellipsis.size()).x;

            if (ellipsisWidth > availableWidth)
            {
                drawList->PopClipRect();
                return;
            }

            std::vector<const char*> boundaries;
            boundaries.reserve(text.size() + 1);
            boundaries.push_back(begin);

            for (const char* cursor = begin; cursor < end;)
            {
                const unsigned char c = static_cast<unsigned char>(*cursor);
                std::size_t length = 1;

                if ((c & 0x80u) == 0x00u)
                    length = 1;
                else if ((c & 0xE0u) == 0xC0u)
                    length = 2;
                else if ((c & 0xF0u) == 0xE0u)
                    length = 3;
                else if ((c & 0xF8u) == 0xF0u)
                    length = 4;

                cursor += std::min<std::size_t>(
                    length,
                    static_cast<std::size_t>(end - cursor));
                boundaries.push_back(cursor);
            }

            std::size_t low = 0;
            std::size_t high = boundaries.size() - 1;

            while (low < high)
            {
                const std::size_t middle = (low + high + 1) / 2;
                const float width =
                    ImGui::CalcTextSize(begin, boundaries[middle]).x +
                    ellipsisWidth;

                if (width <= availableWidth)
                    low = middle;
                else
                    high = middle - 1;
            }

            const char* visibleEnd = boundaries[low];
            drawList->AddText(textPos, color, begin, visibleEnd);

            const float visibleWidth = ImGui::CalcTextSize(begin, visibleEnd).x;
            drawList->AddText(
                ImVec2(textPos.x + visibleWidth, textPos.y),
                color,
                ellipsis.data(),
                ellipsis.data() + ellipsis.size());

            drawList->PopClipRect();
        }

        void DrawFolderIcon(
            ImDrawList* drawList,
            const ImVec2& pos,
            ImU32 color)
        {
            const float width = Scale(17.0f);
            const float height = Scale(13.0f);
            const float tabWidth = Scale(7.0f);
            const float tabHeight = Scale(3.5f);
            const float rounding = Scale(2.0f);

            const ImVec2 bodyMin(pos.x, pos.y + tabHeight);
            const ImVec2 bodyMax(pos.x + width, pos.y + tabHeight + height);

            drawList->AddRect(
                bodyMin,
                bodyMax,
                color,
                rounding,
                ImDrawFlags_RoundCornersAll,
                Scale(1.5f));

            drawList->AddLine(
                ImVec2(pos.x + Scale(1.0f), pos.y + tabHeight),
                ImVec2(pos.x + Scale(1.0f), pos.y + Scale(1.0f)),
                color,
                Scale(1.5f));
            drawList->AddLine(
                ImVec2(pos.x + Scale(1.0f), pos.y + Scale(1.0f)),
                ImVec2(pos.x + tabWidth, pos.y + Scale(1.0f)),
                color,
                Scale(1.5f));
            drawList->AddLine(
                ImVec2(pos.x + tabWidth, pos.y + Scale(1.0f)),
                ImVec2(pos.x + tabWidth + Scale(2.5f), pos.y + tabHeight),
                color,
                Scale(1.5f));
        }

        void DrawTreeVisual(
            std::string_view text,
            bool selected,
            bool ancestorHighlighted,
            bool expanded,
            int depth,
            const ImVec2& min,
            const ImVec2& max,
            float rounding,
            bool hovered)
        {
            ImDrawList* drawList = ImGui::GetWindowDrawList();
            const float height = max.y - min.y;

            drawList->AddRectFilled(
                min,
                max,
                RowBackgroundColor(selected, ancestorHighlighted, hovered),
                rounding);
            DrawBorder(drawList, min, max, rounding);

            const float indent = static_cast<float>(depth) * Scale(18.0f);
            const float arrowX = min.x + Scale(14.0f) + indent;
            const float centerY = min.y + height * 0.5f;
            const ImU32 foreground = ImGui::GetColorU32(ImGuiCol_Text);

            DrawChevron(
                drawList,
                ImVec2(arrowX, centerY),
                expanded ? ChevronDirection::Down : ChevronDirection::Right,
                foreground);

            const float iconX = arrowX + Scale(15.0f);
            const float iconY = centerY - Scale(8.25f);
            DrawFolderIcon(drawList, ImVec2(iconX, iconY), foreground);

            const ImVec2 textSize = ImGui::CalcTextSize(
                text.data(),
                text.data() + text.size());
            const ImVec2 textPos(
                iconX + Scale(25.0f),
                min.y + (height - textSize.y) * 0.5f);

            DrawTextEllipsis(
                drawList,
                textPos,
                max.x - Scale(12.0f),
                foreground,
                text);
        }
    }

    bool MenuRow(
        std::string_view text,
        bool selected,
        bool enabled,
        bool closePopup,
        bool showChevron)
    {
        const ImGuiStyle& style = ImGui::GetStyle();
        const ImVec2 textSize = ImGui::CalcTextSize(
            text.data(),
            text.data() + text.size());

        const float trailingAreaWidth = Scale(26.0f);
        const float minimumWidth = Scale(102.0f);
        const float rounding = Scale(7.0f);
        const float height = ImGui::GetFrameHeight();

        const float availableWidth = ImGui::GetContentRegionAvail().x;
        const float width = std::max(minimumWidth, availableWidth);

        ImGui::PushID(text.data(), text.data() + text.size());

        if (!enabled)
            ImGui::BeginDisabled();

        const bool clicked = ImGui::InvisibleButton("##menu_row", ImVec2(width, height));
        const bool hovered = ImGui::IsItemHovered();
        const bool active = ImGui::IsItemActive();
        const ImVec2 min = ImGui::GetItemRectMin();
        const ImVec2 max = ImGui::GetItemRectMax();
        ImDrawList* drawList = ImGui::GetWindowDrawList();

        const ImU32 backgroundColor =
            active
                ? ImGui::GetColorU32(ImGuiCol_HeaderActive)
                : RowBackgroundColor(selected, false, hovered);

        drawList->AddRectFilled(min, max, backgroundColor, rounding);
        DrawBorder(drawList, min, max, rounding);

        const ImVec2 textPosition(
            min.x + style.FramePadding.x,
            min.y + (height - textSize.y) * 0.5f);

        DrawTextEllipsis(
            drawList,
            textPosition,
            max.x - trailingAreaWidth,
            ImGui::GetColorU32(enabled ? ImGuiCol_Text : ImGuiCol_TextDisabled),
            text);

        if (selected)
        {
            const float centerX = max.x - trailingAreaWidth * 0.5f;
            const float centerY = min.y + height * 0.5f;
            const ImU32 checkColor = ImGui::GetColorU32(ImGuiCol_CheckMark);

            drawList->AddLine(
                ImVec2(centerX - Scale(5.0f), centerY),
                ImVec2(centerX - Scale(1.0f), centerY + Scale(4.0f)),
                checkColor,
                Scale(2.0f));
            drawList->AddLine(
                ImVec2(centerX - Scale(1.0f), centerY + Scale(4.0f)),
                ImVec2(centerX + Scale(6.0f), centerY - Scale(5.0f)),
                checkColor,
                Scale(2.0f));
        }
        else if (showChevron)
        {
            DrawChevron(
                drawList,
                ImVec2(
                    max.x - trailingAreaWidth * 0.5f,
                    min.y + height * 0.5f),
                ChevronDirection::Right,
                ImGui::GetColorU32(ImGuiCol_TextDisabled));
        }

        if (!enabled)
            ImGui::EndDisabled();

        const bool accepted = clicked && enabled;

        if (accepted && closePopup)
            ImGui::CloseCurrentPopup();

        ImGui::PopID();
        return accepted;
    }

    bool SelectableRow(
        const void* id,
        std::string_view text,
        bool selected,
        float height,
        float leftPadding,
        float rounding,
        bool showTrailingDot)
    {
        height = Scale(height);
        leftPadding = Scale(leftPadding);
        rounding = Scale(rounding);

        ImGui::PushID(id);

        const float width = std::max(1.0f, ImGui::GetContentRegionAvail().x);
        const bool clicked = ImGui::InvisibleButton(
            "##selectable_row",
            ImVec2(width, height));
        const bool hovered = ImGui::IsItemHovered();

        const ImVec2 min = ImGui::GetItemRectMin();
        const ImVec2 max = ImGui::GetItemRectMax();
        ImDrawList* drawList = ImGui::GetWindowDrawList();

        drawList->AddRectFilled(
            min,
            max,
            RowBackgroundColor(selected, false, hovered),
            rounding);
        DrawBorder(drawList, min, max, rounding);

        const float rightPadding = Scale(12.0f);
        const float dotRadius = Scale(4.0f);
        const float dotRightPadding = Scale(14.0f);
        const float dotReservedWidth = Scale(28.0f);

        const ImVec2 textSize = ImGui::CalcTextSize(
            text.data(),
            text.data() + text.size());
        const ImVec2 textPos(
            min.x + leftPadding,
            min.y + (height - textSize.y) * 0.5f);
        const float textMaxX =
            max.x - (showTrailingDot ? dotReservedWidth : rightPadding);

        DrawTextEllipsis(
            drawList,
            textPos,
            textMaxX,
            ImGui::GetColorU32(ImGuiCol_Text),
            text);

        if (showTrailingDot)
        {
            drawList->AddCircleFilled(
                ImVec2(
                    max.x - dotRightPadding,
                    min.y + height * 0.5f),
                dotRadius,
                ImGui::GetColorU32(ImGuiCol_CheckMark),
                16);
        }

        ImGui::PopID();
        return clicked;
    }

    TreeRowResult TreeRow(
        const void* id,
        std::string_view text,
        bool selected,
        bool ancestorHighlighted,
        bool expanded,
        int depth,
        float height,
        float rounding)
    {
        TreeRowResult result;
        height = Scale(height);
        rounding = Scale(rounding);

        ImGui::PushID(id);

        const float width = std::max(1.0f, ImGui::GetContentRegionAvail().x);
        result.Clicked = ImGui::InvisibleButton(
            "##tree_row",
            ImVec2(width, height));
        result.DoubleClicked =
            ImGui::IsItemHovered() &&
            ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
        result.ToggleRequested = result.DoubleClicked;

        const bool hovered = ImGui::IsItemHovered();
        const ImVec2 min = ImGui::GetItemRectMin();
        const ImVec2 max = ImGui::GetItemRectMax();

        DrawTreeVisual(
            text,
            selected,
            ancestorHighlighted,
            expanded,
            depth,
            min,
            max,
            rounding,
            hovered);

        const float arrowX =
            min.x + Scale(14.0f) + static_cast<float>(depth) * Scale(18.0f);

        if (result.Clicked && ImGui::GetMousePos().x <= arrowX + Scale(12.0f))
            result.ToggleRequested = true;

        ImGui::PopID();
        return result;
    }

    bool BackButton()
    {
        const float buttonSize = Scale(22.0f);

        const ImVec2 pos = ImGui::GetCursorScreenPos();

        ImGui::InvisibleButton("##HeaderBack", ImVec2(buttonSize, buttonSize));

        const bool clicked = ImGui::IsItemClicked();
        const bool hovered = ImGui::IsItemHovered();
        ImDrawList* drawList = ImGui::GetWindowDrawList();

        if (hovered)
        {
            drawList->AddRectFilled(
                ImGui::GetItemRectMin(),
                ImGui::GetItemRectMax(),
                ImGui::GetColorU32(ImGuiCol_HeaderHovered),
                Scale(5.0f));
        }

        const ImVec2 center(pos.x + buttonSize * 0.5f, pos.y + buttonSize * 0.5f);

        DrawChevron(
            drawList,
            center,
            ChevronDirection::Left,
            ImGui::GetColorU32(ImGuiCol_Text));

        return clicked;
    }

    PopupStyle::PopupStyle()
    {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, Scale(10.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Scale(6.0f), Scale(6.0f)));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, Scale(3.0f)));
        ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, Scale(1.0f));
    }

    PopupStyle::~PopupStyle()
    {
        ImGui::PopStyleVar(4);
    }
}
