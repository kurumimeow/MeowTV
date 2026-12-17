#include "Search.hpp"
#include "UI.hpp"
#include "../app/Application.hpp"
#include "../browser/BrowserModel.hpp"
#include "../browser/BrowserNode.hpp"
#include "../media/Folder.hpp"
#include "../media/Media.hpp"
#include "../search/SearchModel.hpp"
#include <imgui.h>
#include <algorithm>
#include <memory>
#include <string_view>

namespace MeowTV::Views
{
    Search::Search(Application& app)
        : m_App(app)
    {
    }

    void Search::Draw()
    {
        constexpr ImGuiWindowFlags flags =
            ImGuiWindowFlags_NoScrollbar |
            ImGuiWindowFlags_NoScrollWithMouse;

        if (!ImGui::Begin("Search", nullptr, flags))
        {
            ImGui::End();
            return;
        }

        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows))
        {
            m_App.GetWorkspace().SetActiveContentView(ActiveContentView::Search);
        }

        const float spacing = ImGui::GetStyle().ItemSpacing.x;
        const float availableWidth = ImGui::GetContentRegionAvail().x;

        ImGui::SetNextItemWidth(std::max(1.0f, availableWidth));

        const bool submitted =
            ImGui::InputTextWithHint(
                "##SearchQuery",
                "Search",
                m_Query,
                sizeof(m_Query),
                ImGuiInputTextFlags_EnterReturnsTrue);

        if (submitted)
            ExecuteSearch();

        const float clearWidth =
            ImGui::CalcTextSize("Clear").x +
            ImGui::GetStyle().FramePadding.x * 2.0f;
        const float searchWidth =
            ImGui::CalcTextSize("Search").x +
            ImGui::GetStyle().FramePadding.x * 2.0f;
        const float buttonsWidth = clearWidth + spacing + searchWidth;

        ImGui::SetCursorPosX(
            ImGui::GetCursorPosX() +
            std::max(0.0f, (availableWidth - buttonsWidth) * 0.5f));

        if (ImGui::Button("Clear", ImVec2(clearWidth, 0.0f)))
        {
            m_Query[0] = '\0';
            m_App.SearchAsync({});
        }

        ImGui::SameLine();

        if (ImGui::Button("Search", ImVec2(searchWidth, 0.0f)))
            ExecuteSearch();

        ImGui::Separator();

        const bool focused = DrawRows();
        HandleKeyboard(focused);

        ImGui::End();
    }

    bool Search::DrawRows()
    {
        const float rowSpacing = UI::Scale(RowSpacing);
        const float itemHeight = UI::Scale(ItemHeight);

        ImGui::PushStyleVar(
            ImGuiStyleVar_ItemSpacing,
            ImVec2(ImGui::GetStyle().ItemSpacing.x, rowSpacing));

        ImGui::BeginChild(
            "##FrontendSearchRows",
            ImVec2(0.0f, 0.0f),
            false,
            ImGuiWindowFlags_HorizontalScrollbar);

        auto& search = m_App.Search();
        const auto& rows = search.Tree().VisibleRows();

        if (rows.empty())
        {
            ImGui::TextDisabled(
                m_Query[0] != '\0'
                    ? "No search results."
                    : "Enter a search query and press Enter.");
        }
        else
        {
            ImGuiListClipper clipper;
            clipper.Begin(static_cast<int>(rows.size()), itemHeight);

            while (clipper.Step())
            {
                for (int index = clipper.DisplayStart; index < clipper.DisplayEnd; ++index)
                {
                    const auto& row = rows[static_cast<std::size_t>(index)];

                    DrawRow(row.Node, row.Depth);
                }
            }
        }

        const bool focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows);

        ImGui::EndChild();
        ImGui::PopStyleVar();

        return focused;
    }

    void Search::DrawRow(BrowserNode* node, int depth)
    {
        if (!node || node->IsFiltered() || !node->Item)
            return;

        switch (node->Item->ItemType())
        {
        case LibraryItemType::Folder:
            DrawFolder(node, depth);
            break;

        case LibraryItemType::Media:
            DrawMedia(node, depth);
            break;
        }
    }

    void Search::DrawFolder(BrowserNode* node, int depth)
    {
        auto& model = m_App.Search().Browser();
        auto* folder = static_cast<Folder*>(node->Item.get());

        const bool selected = model.IsSelected(node);

        const UI::TreeRowResult row = UI::TreeRow(
            node,
            folder->Name,
            selected,
            !selected && IsSelectedAncestor(node),
            node->IsExpanded(),
            depth,
            RowHeight);

        if (row.Clicked)
            model.Select(node);

        if (row.ToggleRequested)
            ToggleFolder(node);
    }

    void Search::DrawMedia(BrowserNode* node, int depth)
    {
        auto& model = m_App.Search().Browser();
        auto* media = static_cast<Media*>(node->Item.get());

        ImGui::PushID(static_cast<int>(media->Id));

        const float indent = static_cast<float>(depth) * 18.0f;

        const Media* current = m_App.Playback().Current().get();
        const bool playing = current && current->Id == media->Id;

        const bool clicked = UI::SelectableRow(
            node,
            media->Name,
            model.IsSelected(node),
            RowHeight,
            30.0f + indent,
            8.0f,
            playing);

        const bool doubleClicked =
            ImGui::IsItemHovered() &&
            ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);

        ImGui::PopID();

        if (clicked)
        {
            model.Select(node);

            if (media->Type == MediaType::Live)
            {
                m_App.LoadGuideChannelExtendedEPGAsync();
            }

            if (media->Type == MediaType::Movie && !media->DetailsLoaded)
            {
                m_App.Commands().LoadSelectedDetailsAsync();
            }
        }

        if (doubleClicked)
        {
            model.Select(node);
            m_App.PlayAsync(std::static_pointer_cast<Media>(node->Item));
        }
    }

    void Search::ToggleFolder(BrowserNode* node)
    {
        if (!node || !node->Item)
            return;

        auto& model = m_App.Search().Browser();
        auto* folder = static_cast<Folder*>(node->Item.get());

        model.Select(node);

        if (node->IsExpanded())
        {
            model.CollapseSelected();
            return;
        }

        model.ExpandSelected();

        // The Search node owns its own BrowserNode, but it references the
        // exact same Folder/Media objects as the main Browser. Always route
        // loading through the Browser loading pipeline. If the folder was
        // already loaded, LoadSearchChildrenAsync() simply mirrors the
        // Browser children into this Search node instead of requesting data
        // again.
        m_App.LoadSearchChildrenAsync();
    }

    void Search::HandleKeyboard(bool focused)
    {
        if (!focused)
            return;

        auto& model = m_App.Search().Browser();

        if (ImGui::IsKeyPressed(ImGuiKey_UpArrow))
            model.SelectPrevious();

        if (ImGui::IsKeyPressed(ImGuiKey_DownArrow))
            model.SelectNext();

        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow))
        {
            model.CollapseSelected();
        }

        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow))
        {
            auto* selected = model.Selected();

            if (selected && selected->Item && selected->Item->ItemType() == LibraryItemType::Folder)
            {
                model.ExpandSelected();
                m_App.LoadSearchChildrenAsync();
            }
            else
            {
                model.ExpandSelected();
            }
        }

        if (ImGui::IsKeyPressed(ImGuiKey_Backspace))
            model.SelectParent();

        if (ImGui::IsKeyPressed(ImGuiKey_Enter))
        {
            auto* selected = model.Selected();

            if (selected && selected->Item && selected->Item->ItemType() == LibraryItemType::Media)
            {
                m_App.PlayAsync(std::static_pointer_cast<Media>(selected->Item));
            }
        }
    }

    bool Search::IsSelectedAncestor(const BrowserNode* node) const
    {
        if (!node)
            return false;

        for (BrowserNode* current = m_App.Search().Browser().Selected();
             current;
             current = current->Parent)
        {
            if (current == node)
                return true;
        }

        return false;
    }

    void Search::ExecuteSearch()
    {
        m_App.SearchAsync(std::string_view(m_Query));
    }
}
