#include "Profiles.hpp"
#include "UI.hpp"
#include "../app/Application.hpp"
#include "../profiles/Profile.hpp"
#include <imgui.h>
#include <cfloat>
#include <memory>

namespace MeowTV::Views
{
    namespace
    {
        void DrawCenteredText(const char* text)
        {
            if (!text)
                return;

            const float textWidth = ImGui::CalcTextSize(text).x;
            const float availableWidth = ImGui::GetContentRegionAvail().x;

            if (textWidth < availableWidth)
            {
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (availableWidth - textWidth) * 0.5f);
                ImGui::TextUnformatted(text);
            }
            else
            {
                ImGui::TextWrapped("%s", text);
            }
        }
    }
    Profiles::Profiles(Application& app) :
        m_App(app),
        m_Editor(app)
    {
    }

    void Profiles::Draw()
    {
        constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;

        if (!ImGui::Begin("Profiles", nullptr, flags))
        {
            ImGui::End();
            m_Editor.Draw();
            return;
        }

        DrawToolbar();
        ImGui::Separator();
        DrawList();

        // Delete only after list iteration has completed. Removing a profile
        // while iterating ProfileManager::Profiles() would invalidate it.
        DrawDeletePopup();

        ImGui::End();
        m_Editor.Draw();
    }

    void Profiles::DrawToolbar()
    {
        if (ImGui::Button("Add"))
            ImGui::OpenPopup("##FrontendCreateProfile");

        DrawCreatePopup();

        ImGui::SameLine();

        if (ImGui::Button("Edit"))
        {
            if (auto* profile = m_App.ProfileSelection().Selected())
                m_Editor.Edit(*profile);
        }

        ImGui::SameLine();

        if (ImGui::Button("Delete"))
        {
            if (auto* profile = m_App.ProfileSelection().Selected())
                RequestDelete(*profile);
        }

        ImGui::SameLine();

        if (ImGui::Button("Refresh"))
        {
            m_App.Commands().RefreshAsync();
        }
    }

    void Profiles::DrawCreatePopup()
    {
        const UI::PopupStyle popupStyle;

        if (!ImGui::BeginPopup("##FrontendCreateProfile"))
            return;

        if (UI::MenuRow("M3U"))
            m_Editor.Create(std::make_unique<M3UProfile>());

        if (UI::MenuRow("Xtream"))
            m_Editor.Create(std::make_unique<XtreamProfile>());

        if (UI::MenuRow("MAG"))
            m_Editor.Create(std::make_unique<MAGProfile>());

        ImGui::EndPopup();
    }

    void Profiles::DrawList()
    {
        const float rowSpacing = UI::Scale(5.0f);

        ImGui::PushStyleVar(
            ImGuiStyleVar_ItemSpacing,
            ImVec2(ImGui::GetStyle().ItemSpacing.x, rowSpacing));

        if (ImGui::BeginChild("##FrontendProfilesList", ImVec2(0.0f, 0.0f)))
        {
            for (const auto& profile : m_App.Profiles().Profiles())
            {
                if (profile)
                    DrawProfile(*profile);
            }
        }

        ImGui::EndChild();
        ImGui::PopStyleVar();
    }

    void Profiles::DrawProfile(Profile& profile)
    {
        const bool selected = m_App.ProfileSelection().IsSelected(&profile);
        const bool active = m_App.ProfileSelection().IsActivated(&profile);

        if (UI::SelectableRow(
            &profile,
            profile.Name,
            selected,
            38.0f,
            14.0f,
            8.0f,
            active))
        {
            m_App.ProfileSelection().Select(&profile);
        }

        if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
        {
            m_App.ProfileSelection().Select(&profile);
            m_App.Commands().RefreshAsync();
        }

        const UI::PopupStyle popupStyle;

        if (!ImGui::BeginPopupContextItem())
            return;

        if (UI::MenuRow("Refresh"))
        {
            m_App.ProfileSelection().Select(&profile);
            m_App.Commands().RefreshAsync();
        }

        if (UI::MenuRow("Edit"))
            m_Editor.Edit(profile);

        if (UI::MenuRow("Delete"))
            RequestDelete(profile);

        ImGui::EndPopup();
    }

    void Profiles::RequestDelete(const Profile& profile)
    {
        m_DeleteProfileId = profile.Id;
        m_DeleteOpenRequested = true;
    }

    void Profiles::DrawDeletePopup()
    {
        if (m_DeleteOpenRequested)
        {
            ImGui::OpenPopup("##FrontendDeleteProfile");
            m_DeleteOpenRequested = false;
        }

        const float popupWidth = UI::Scale(320.0f);

        ImGui::SetNextWindowSizeConstraints(ImVec2(popupWidth, 0.0f), ImVec2(popupWidth, FLT_MAX));

        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));

        const UI::PopupStyle popupStyle;

        constexpr ImGuiWindowFlags flags =
            ImGuiWindowFlags_AlwaysAutoResize |
            ImGuiWindowFlags_NoTitleBar |
            ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoSavedSettings;

        if (!ImGui::BeginPopupModal("##FrontendDeleteProfile", nullptr, flags))
        {
            return;
        }

        auto* profile = m_App.Profiles().Find(m_DeleteProfileId);

        if (!profile)
        {
            m_DeleteProfileId.clear();
            ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
            return;
        }

        constexpr const char* title = "Delete Profile";
        const float titleWidth = ImGui::CalcTextSize(title).x;
        const float availableWidth = ImGui::GetContentRegionAvail().x;

        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (availableWidth - titleWidth) * 0.5f);
        ImGui::TextUnformatted(title);

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        DrawCenteredText("Are you sure you want to delete this profile?");
        ImGui::Spacing();

        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x);
        DrawCenteredText(profile->Name.c_str());
        ImGui::PopTextWrapPos();
        ImGui::Spacing();

        if (m_App.IsRefreshing())
        {
            ImGui::TextWrapped("Wait for the current profile refresh to finish before deleting.");
            ImGui::Spacing();
        }

        const float buttonSpacing = UI::Scale(8.0f);
        const float buttonHeight = UI::Scale(32.0f);

        const float totalWidth = ImGui::GetContentRegionAvail().x;
        const float buttonWidth = (totalWidth - buttonSpacing) * 0.5f;

        ImGui::BeginDisabled(m_App.IsRefreshing());

        if (ImGui::Button("Delete", ImVec2(buttonWidth, buttonHeight)))
        {
            m_App.ProfileSelection().Select(profile);
            m_App.Commands().DeleteProfile();
            m_DeleteProfileId.clear();
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndDisabled();

        ImGui::SameLine(0.0f, buttonSpacing);

        if (ImGui::Button("Cancel", ImVec2(buttonWidth, buttonHeight)))
        {
            m_DeleteProfileId.clear();
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}
