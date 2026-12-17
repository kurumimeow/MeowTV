#include "ProfileEditor.hpp"
#include "UI.hpp"
#include "../app/Application.hpp"
#include "../profiles/Profile.hpp"
#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>
#include <cfloat>
#include <format>
#include <string>
#include <utility>
#include <algorithm>
#include <cctype>

namespace MeowTV::Views
{
    namespace
    {
        const char* ProviderTypeName(ProviderType type)
        {
            switch (type)
            {
            case ProviderType::M3U:
                return "M3U";

            case ProviderType::Xtream:
                return "Xtream";

            case ProviderType::MAG:
                return "MAG";
            }

            return "";
        }

        bool IsBlank(std::string_view str)
        {
            return std::all_of(str.begin(), str.end(), [](unsigned char c) { return std::isspace(c); });
        }

        void InputRequiredText(const char* label, std::string* value, bool showError, ImGuiInputTextFlags flags = 0)
        {
            const bool isInvalid = showError && IsBlank(*value);

            if (isInvalid)
            {
                ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, UI::Scale(1.0f));
                ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.9f, 0.25f, 0.25f, 1.0f));
            }

            ImGui::InputText(label, value, flags);

            if (isInvalid)
            {
                ImGui::PopStyleColor();
                ImGui::PopStyleVar();
            }
        }

        void Trim(std::string& str)
        {
            const auto first = std::find_if_not(str.begin(), str.end(), [](unsigned char c) {
                return std::isspace(c);
                });
            str.erase(str.begin(), first);

            const auto last = std::find_if_not(str.rbegin(), str.rend(), [](unsigned char c) {
                return std::isspace(c);
                }).base();
            str.erase(last, str.end());
        }

        void TrimUrl(std::string& url)
        {
            Trim(url);

            while (!url.empty() && url.back() == '/')
            {
                url.pop_back();
            }
        }

        void TrimProfileFields(Profile& baseProfile)
        {
            Trim(baseProfile.Name);

            switch (baseProfile.Type())
            {
            case ProviderType::M3U:
            {
                auto& p = static_cast<M3UProfile&>(baseProfile);
                TrimUrl(p.Url);
                break;
            }
            case ProviderType::Xtream:
            {
                auto& p = static_cast<XtreamProfile&>(baseProfile);
                TrimUrl(p.Server);
                Trim(p.Username);
                Trim(p.Password);
                break;
            }
            case ProviderType::MAG:
            {
                auto& p = static_cast<MAGProfile&>(baseProfile);
                TrimUrl(p.Portal);
                Trim(p.MacAddress);
                Trim(p.SerialNumber);
                Trim(p.DeviceId);
                Trim(p.DeviceId2);
                Trim(p.Signature);
                break;
            }
            }
        }
    }

    ProfileEditor::ProfileEditor(Application& app) :
        m_App(app)
    {
    }

    ProfileEditor::~ProfileEditor() = default;

    void ProfileEditor::Create(std::unique_ptr<Profile> profile)
    {
        if (!profile)
            return;

        m_Mode = Mode::Create;
        m_Target = nullptr;
        m_Profile = std::move(profile);
        m_OpenRequested = true;
        m_ShowValidationErrors = false;
    }

    void ProfileEditor::Edit(Profile& profile)
    {
        m_Mode = Mode::Edit;
        m_Target = &profile;
        m_Profile = profile.Clone();
        m_OpenRequested = true;
        m_ShowValidationErrors = false;
    }

    void ProfileEditor::Draw()
    {
        if (!IsOpen() || !m_Profile)
            return;

        if (m_OpenRequested)
        {
            ImGui::OpenPopup("##FrontendProfileEditor");
            m_OpenRequested = false;
        }

        const float popupWidth = UI::Scale(400.0f);

        ImGui::SetNextWindowSizeConstraints(ImVec2(popupWidth, 0.0f), ImVec2(popupWidth, FLT_MAX));

        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(
            viewport->GetCenter(),
            ImGuiCond_Always,
            ImVec2(0.5f, 0.5f));

        const UI::PopupStyle popupStyle;

        constexpr ImGuiWindowFlags flags =
            ImGuiWindowFlags_AlwaysAutoResize |
            ImGuiWindowFlags_NoTitleBar |
            ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoSavedSettings;

        if (!ImGui::BeginPopupModal(
            "##FrontendProfileEditor",
            nullptr,
            flags))
        {
            return;
        }

        const std::string title = std::format(
            "{} Profile ({})",
            m_Mode == Mode::Create ? "Add" : "Edit",
            ProviderTypeName(m_Profile->Type()));

        const float titleWidth = ImGui::CalcTextSize(title.c_str()).x;
        const float availableWidth = ImGui::GetContentRegionAvail().x;

        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (availableWidth - titleWidth) * 0.5f);
        ImGui::TextUnformatted(title.c_str());

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        DrawFields();

        if (m_ShowValidationErrors && !Validate())
        {
            ImGui::Spacing();

            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.3f, 0.3f, 1.0f));

            constexpr const char* text = "Complete all required fields to continue.";
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (availableWidth - ImGui::CalcTextSize(text).x) * 0.5f);
            ImGui::TextUnformatted(text);
            ImGui::PopStyleColor();
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        const float buttonSpacing = UI::Scale(8.0f);
        const float buttonHeight = UI::Scale(32.0f);

        const float totalWidth = ImGui::GetContentRegionAvail().x;
        const float buttonWidth = (totalWidth - buttonSpacing) * 0.5f;

        if (ImGui::Button("Save", ImVec2(buttonWidth, buttonHeight)))
        {
            if (Validate())
            {
                Save();
                ImGui::CloseCurrentPopup();
            }
            else
            {
                m_ShowValidationErrors = true;
            }
        }

        ImGui::SameLine(0.0f, buttonSpacing);

        if (ImGui::Button("Cancel", ImVec2(buttonWidth, buttonHeight)))
        {
            Close();
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }

    bool ProfileEditor::IsOpen() const noexcept
    {
        return m_Mode != Mode::Closed;
    }

    void ProfileEditor::DrawFields()
    {
        switch (m_Profile->Type())
        {
        case ProviderType::M3U:
            DrawM3UFields();
            break;

        case ProviderType::Xtream:
            DrawXtreamFields();
            break;

        case ProviderType::MAG:
            DrawMAGFields();
            break;
        }
    }

    void ProfileEditor::DrawM3UFields()
    {
        auto& profile = static_cast<M3UProfile&>(*m_Profile);

        InputRequiredText("Name", &profile.Name, m_ShowValidationErrors);
        InputRequiredText("URL", &profile.Url, m_ShowValidationErrors);
    }

    void ProfileEditor::DrawXtreamFields()
    {
        auto& profile = static_cast<XtreamProfile&>(*m_Profile);

        InputRequiredText("Name", &profile.Name, m_ShowValidationErrors);
        InputRequiredText("Server", &profile.Server, m_ShowValidationErrors);
        InputRequiredText("Username", &profile.Username, m_ShowValidationErrors);
        InputRequiredText("Password", &profile.Password, m_ShowValidationErrors);
    }

    void ProfileEditor::DrawMAGFields()
    {
        auto& profile = static_cast<MAGProfile&>(*m_Profile);

        InputRequiredText("Name", &profile.Name, m_ShowValidationErrors);
        InputRequiredText("Portal", &profile.Portal, m_ShowValidationErrors);
        InputRequiredText("Mac Address", &profile.MacAddress, m_ShowValidationErrors);
        ImGui::InputText("Serial Number", &profile.SerialNumber);
        ImGui::InputText("Device ID", &profile.DeviceId);
        ImGui::InputText("Device ID2", &profile.DeviceId2);
        ImGui::InputText("Signature", &profile.Signature);
    }

    bool ProfileEditor::Validate() const
    {
        if (!m_Profile || IsBlank(m_Profile->Name))
            return false;

        switch (m_Profile->Type())
        {
        case ProviderType::M3U:
        {
            const auto& p = static_cast<const M3UProfile&>(*m_Profile);
            return !IsBlank(p.Url);
        }

        case ProviderType::Xtream:
        {
            const auto& p = static_cast<const XtreamProfile&>(*m_Profile);
            return !IsBlank(p.Server) && !IsBlank(p.Username) && !IsBlank(p.Password);
        }

        case ProviderType::MAG:
        {
            const auto& p = static_cast<const MAGProfile&>(*m_Profile);
            return !IsBlank(p.Portal) && !IsBlank(p.MacAddress);
        }
        }

        return false;
    }

    void ProfileEditor::Save()
    {
        if (!m_Profile)
            return;

        TrimProfileFields(*m_Profile);

        switch (m_Mode)
        {
        case Mode::Create:
            m_App.Profiles().Add(std::move(m_Profile));
            m_App.Profiles().Save();
            break;

        case Mode::Edit:
            if (m_Target && m_Profile)
            {
                m_App.Providers().Remove(*m_Target);

                m_Target->Copy(*m_Profile);
                m_Target->Dirty = false;

                m_App.Profiles().Save();
            }
            break;

        case Mode::Closed:
            break;
        }

        Close();
    }

    void ProfileEditor::Close()
    {
        m_Mode = Mode::Closed;
        m_Target = nullptr;
        m_Profile.reset();
        m_OpenRequested = false;
        m_ShowValidationErrors = false;
    }
}
