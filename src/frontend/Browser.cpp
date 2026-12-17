#include "Browser.hpp"
#include "UI.hpp"
#include "../app/Application.hpp"
#include "../browser/BrowserModel.hpp"
#include "../browser/BrowserNode.hpp"
#include "../browser/BrowserTree.hpp"
#include "../media/Folder.hpp"
#include "../media/Media.hpp"
#include <imgui.h>
#include <memory>

namespace MeowTV::Views
{
    Browser::Browser(Application& app) :
        m_App(app)
    {
    }

    void Browser::Draw()
    {
        constexpr ImGuiWindowFlags flags =
            ImGuiWindowFlags_NoScrollbar |
            ImGuiWindowFlags_NoScrollWithMouse;

        if (!ImGui::Begin("Browser", nullptr, flags))
        {
            ImGui::End();
            return;
        }

        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows))
        {
            m_App.GetWorkspace().SetActiveContentView(ActiveContentView::Browser);
        }

        const bool focused = DrawRows();
        HandleKeyboard(focused);
        ImGui::End();
    }

    bool Browser::DrawRows()
    {
        const float rowSpacing = UI::Scale(RowSpacing);
        const float itemHeight = UI::Scale(ItemHeight);

        ImGui::PushStyleVar(
            ImGuiStyleVar_ItemSpacing,
            ImVec2(
                ImGui::GetStyle().ItemSpacing.x,
                rowSpacing));

        ImGui::BeginChild(
            "##FrontendBrowserRows",
            ImVec2(0.0f, 0.0f),
            false,
            ImGuiWindowFlags_HorizontalScrollbar);

        // BrowserTree caches this flattened list and rebuilds it only when
        // expansion/filtering changes. The clipper keeps very large IPTV
        // libraries cheap by submitting only visible rows to ImGui.
        const auto& rows = m_App.Tree().VisibleRows();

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

        const bool focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows);

        ImGui::EndChild();
        ImGui::PopStyleVar();

        return focused;
    }

    void Browser::DrawRow(BrowserNode* node, int depth)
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

    void Browser::DrawFolder(BrowserNode* node, int depth)
    {
        auto& model = m_App.Browser();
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

    void Browser::DrawMedia(BrowserNode* node, int depth)
    {
        auto& model = m_App.Browser();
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
            m_App.Commands().Play();
    }

    void Browser::ToggleFolder(BrowserNode* node)
    {
        if (!node || !node->Item)
            return;

        auto& model = m_App.Browser();
        auto* folder = static_cast<Folder*>(node->Item.get());

        // Select first so BrowserModel invalidates BrowserTree's visible-row
        // cache through the same path as keyboard expansion/collapse.
        model.Select(node);

        if (node->IsExpanded())
        {
            model.CollapseSelected();
            return;
        }

        model.ExpandSelected();

        if (!folder->ChildrenLoaded)
            m_App.Commands().LoadChildrenAsync();
    }

    void Browser::HandleKeyboard(bool focused)
    {
        if (!focused)
            return;

        auto& model = m_App.Browser();

        if (ImGui::IsKeyPressed(ImGuiKey_UpArrow))
            model.SelectPrevious();

        if (ImGui::IsKeyPressed(ImGuiKey_DownArrow))
            model.SelectNext();

        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow))
            model.CollapseSelected();

        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow))
            model.ExpandSelected();

        if (ImGui::IsKeyPressed(ImGuiKey_Backspace))
            model.SelectParent();

        if (ImGui::IsKeyPressed(ImGuiKey_Enter))
            m_App.Commands().Play();
    }

    bool Browser::IsSelectedAncestor(const BrowserNode* node) const
    {
        if (!node)
            return false;

        for (BrowserNode* current = m_App.Browser().Selected();
             current;
             current = current->Parent)
        {
            if (current == node)
                return true;
        }

        return false;
    }
}
