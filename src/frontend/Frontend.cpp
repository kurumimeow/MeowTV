#include "Frontend.hpp"
#include "UI.hpp"
#include "../app/Application.hpp"
#include <imgui.h>
#include <imgui_internal.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>

namespace
{
    constexpr float ProfileColumnRatio = 0.21f;
    constexpr float BrowserColumnRatio = 0.25f;
    constexpr float MinimumSplitRatio = 0.05f;
    constexpr float MaximumSplitRatio = 0.95f;

    float SplitRatio(const ImGuiDockNode* first, const ImGuiDockNode* second)
    {
        if (!first || !second)
            return 0.0f;

        const float total = first->SizeRef.x + second->SizeRef.x;
        if (total <= 1.0f)
            return 0.0f;

        return std::clamp(
            first->SizeRef.x / total,
            MinimumSplitRatio,
            MaximumSplitRatio);
    }

    void BuildThreeColumnLayout(
        ImGuiID dockspaceId,
        const ImVec2& dockspacePos,
        const ImVec2& dockspaceSize,
        float profileRatio,
        float browserRatio)
    {
        ImGui::DockBuilderRemoveNode(dockspaceId);
        ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodePos(dockspaceId, dockspacePos);
        ImGui::DockBuilderSetNodeSize(dockspaceId, dockspaceSize);

        ImGuiID remainingId = dockspaceId;
        ImGuiID profileId = 0;
        ImGuiID browserId = 0;

        ImGui::DockBuilderSplitNode(
            remainingId,
            ImGuiDir_Left,
            profileRatio,
            &profileId,
            &remainingId);

        ImGui::DockBuilderSplitNode(
            remainingId,
            ImGuiDir_Left,
            browserRatio,
            &browserId,
            &remainingId);

        ImGui::DockBuilderDockWindow("Profiles", profileId);
        ImGui::DockBuilderDockWindow("Browser", browserId);
        ImGui::DockBuilderDockWindow("Search", browserId);
        ImGui::DockBuilderDockWindow("Guide", browserId);
        ImGui::DockBuilderDockWindow("Playback", remainingId);
        ImGui::DockBuilderFinish(dockspaceId);
    }

    bool HasSavedDockLayout()
    {
        const char* iniFilename = ImGui::GetIO().IniFilename;
        if (!iniFilename || *iniFilename == '\0')
            return false;

        std::error_code error;
        if (!std::filesystem::exists(iniFilename, error) || error)
            return false;

        std::ifstream file(iniFilename, std::ios::binary);
        if (!file)
            return false;

        const std::string contents{
            std::istreambuf_iterator<char>{file},
            std::istreambuf_iterator<char>{} };

        return contents.find("[Docking][Data]") != std::string::npos;
    }

    bool RemoveCentralNodeSizing(ImGuiDockNode* node)
    {
        if (!node)
            return false;

        bool changed = false;

        if ((node->LocalFlags & ImGuiDockNodeFlags_CentralNode) != 0)
        {
            node->SetLocalFlags(node->LocalFlags & ~ImGuiDockNodeFlags_CentralNode);
            changed = true;
        }

        if (node->CentralNode != nullptr)
        {
            node->CentralNode = nullptr;
            changed = true;
        }

        if (node->HasCentralNodeChild)
        {
            node->HasCentralNodeChild = false;
            changed = true;
        }

        changed |= RemoveCentralNodeSizing(node->ChildNodes[0]);
        changed |= RemoveCentralNodeSizing(node->ChildNodes[1]);
        return changed;
    }
}

namespace MeowTV
{
    Frontend::Frontend(Application& app) :
        m_App(app),
        m_Profiles(app),
        m_Browser(app),
        m_Search(app),
        m_Guide(app),
        m_Playback(app)
    {
    }

    void Frontend::Draw()
    {
        DrawDockspace();

        m_Profiles.Draw();
        m_Browser.Draw();
        m_Search.Draw();
        m_Guide.Draw();
        m_Playback.Draw();

        EnsureContentViewsDocked();
        CaptureDockRatios();

        // Draw the modal last so it stays above all docked views.
        DrawLoadingModal();
    }

    void Frontend::DrawDockspace()
    {
        ImGuiViewport* viewport = ImGui::GetMainViewport();

        ImGui::SetNextWindowPos(viewport->WorkPos);
        ImGui::SetNextWindowSize(viewport->WorkSize);
        ImGui::SetNextWindowViewport(viewport->ID);

        constexpr ImGuiWindowFlags flags =
            ImGuiWindowFlags_NoDocking |
            ImGuiWindowFlags_NoTitleBar |
            ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoBringToFrontOnFocus |
            ImGuiWindowFlags_NoNavFocus;
            // | ImGuiWindowFlags_MenuBar;

        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);

        ImGui::Begin("MainDockSpace", nullptr, flags);

        ImGui::PopStyleVar(2);

        // DrawMenuBar();

        const ImGuiID dockspaceId = ImGui::GetID("MainDockSpace");
        m_DockspaceId = dockspaceId;

        const ImVec2 dockspacePos = ImGui::GetCursorScreenPos();
        const ImVec2 dockspaceSize = ImGui::GetContentRegionAvail();

        // Older MeowTV layouts used a central node. Remove that legacy
        // sizing policy once so the current split ratios can be captured and
        // maintained explicitly when the dockspace width changes.
        if (!m_DockSizingMigrated)
        {
            if (ImGuiDockNode* rootNode = ImGui::DockBuilderGetNode(dockspaceId))
            {
                if (RemoveCentralNodeSizing(rootNode))
                    ImGui::MarkIniSettingsDirty();

                m_DockSizingMigrated = true;
            }
        }

        ImGui::DockSpace(dockspaceId, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_None);

        const bool hasUsableSize = dockspaceSize.x > 1.0f && dockspaceSize.y > 1.0f;

        if (hasUsableSize && !m_DockLayoutChecked)
        {
            m_DockLayoutChecked = true;

            if (!HasSavedDockLayout())
            {
                constexpr float BrowserRatioOfRemaining =
                    BrowserColumnRatio / (1.0f - ProfileColumnRatio);

                BuildThreeColumnLayout(
                    dockspaceId,
                    dockspacePos,
                    dockspaceSize,
                    ProfileColumnRatio,
                    BrowserRatioOfRemaining);
            }
        }
        else if (
            hasUsableSize &&
            m_DockRatiosValid &&
            m_LastDockspaceWidth > 1.0f &&
            std::abs(dockspaceSize.x - m_LastDockspaceWidth) > 0.5f)
        {
            // Dear ImGui normally keeps parts of a dock tree at their old
            // SizeRef (pixel) width when the host changes size. Rebuild this
            // simple three-column tree with the ratios captured on the
            // previous frame so maximize/restore and live resizing preserve
            // the user's current splitter proportions.
            BuildThreeColumnLayout(
                dockspaceId,
                dockspacePos,
                dockspaceSize,
                m_ProfileSplitRatio,
                m_BrowserSplitRatio);
        }

        if (hasUsableSize)
            m_LastDockspaceWidth = dockspaceSize.x;

        ImGui::End();
    }

    void Frontend::EnsureContentViewsDocked()
    {
        if (m_ContentViewDockMigrationChecked)
            return;

        ImGuiWindow* browser = ImGui::FindWindowByName("Browser");
        ImGuiWindow* search = ImGui::FindWindowByName("Search");
        ImGuiWindow* guide = ImGui::FindWindowByName("Guide");

        if (!browser || !search || !guide || !browser->DockNode)
            return;

        m_ContentViewDockMigrationChecked = true;

        // Search and Guide are tabs of Browser, not additional columns. This
        // migration only runs once so the user can later undock or rearrange
        // those views without MeowTV forcing them back.
        bool changed = false;

        if (search->DockNode != browser->DockNode)
        {
            ImGui::DockBuilderDockWindow("Search", browser->DockNode->ID);
            changed = true;
        }

        if (guide->DockNode != browser->DockNode)
        {
            ImGui::DockBuilderDockWindow("Guide", browser->DockNode->ID);
            changed = true;
        }

        if (changed)
        {
            ImGui::DockBuilderFinish(m_DockspaceId);
            ImGui::MarkIniSettingsDirty();
        }

        // Keep Browser as the initially selected tab. After this first frame
        // the user is free to switch between Browser, Search and Guide normally.
        ImGui::SetWindowFocus("Browser");
    }

    void Frontend::CaptureDockRatios()
    {
        if (m_DockspaceId == 0)
        {
            m_DockRatiosValid = false;
            return;
        }

        ImGuiDockNode* root = ImGui::DockBuilderGetNode(m_DockspaceId);

        ImGuiWindow* profiles = ImGui::FindWindowByName("Profiles");
        ImGuiWindow* browser = ImGui::FindWindowByName("Browser");
        ImGuiWindow* playback = ImGui::FindWindowByName("Playback");

        if (!root || !profiles || !browser || !playback ||
            !profiles->DockNode || !browser->DockNode || !playback->DockNode)
        {
            m_DockRatiosValid = false;
            return;
        }

        ImGuiDockNode* profileNode = profiles->DockNode;
        ImGuiDockNode* browserNode = browser->DockNode;
        ImGuiDockNode* playbackNode = playback->DockNode;
        ImGuiDockNode* remainingNode = browserNode->ParentNode;

        // Ratio maintenance is intentionally limited to MeowTV's standard
        // three-column topology. If the user creates a different layout or
        // undocks a view, leave Dear ImGui fully in control instead of
        // forcing the windows back into the default arrangement.
        const bool isThreeColumnLayout =
            remainingNode != nullptr &&
            profileNode->ParentNode == root &&
            playbackNode->ParentNode == remainingNode &&
            remainingNode->ParentNode == root &&
            root->SplitAxis == ImGuiAxis_X &&
            remainingNode->SplitAxis == ImGuiAxis_X &&
            root->ChildNodes[0] == profileNode &&
            root->ChildNodes[1] == remainingNode &&
            remainingNode->ChildNodes[0] == browserNode &&
            remainingNode->ChildNodes[1] == playbackNode;

        if (!isThreeColumnLayout)
        {
            m_DockRatiosValid = false;
            return;
        }

        const float profileRatio = SplitRatio(profileNode, remainingNode);
        const float browserRatio = SplitRatio(browserNode, playbackNode);

        if (profileRatio <= 0.0f || browserRatio <= 0.0f)
        {
            m_DockRatiosValid = false;
            return;
        }

        m_ProfileSplitRatio = profileRatio;
        m_BrowserSplitRatio = browserRatio;
        m_DockRatiosValid = true;
    }

    void Frontend::DrawMenuBar()
    {
        if (!ImGui::BeginMenuBar())
            return;

        if (ImGui::BeginMenu("File"))
        {
            // These entries intentionally retain the current behavior; their
            // commands are not wired yet.
            ImGui::MenuItem("Refresh");
            ImGui::Separator();
            ImGui::MenuItem("Exit");
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("View"))
        {
            if (m_Playback.IsFullscreen())
            {
                ImGui::TextDisabled("Playback is fullscreen");
            }
            else
            {
                const bool pictureInPicture = m_Playback.IsPictureInPicture();

                if (ImGui::MenuItem(
                    pictureInPicture
                        ? "Exit Picture in Picture"
                        : "Picture in Picture"))
                {
                    m_Playback.SetPictureInPicture(!pictureInPicture);
                }
            }

            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Help"))
            ImGui::EndMenu();

        ImGui::EndMenuBar();
    }

    void Frontend::DrawLoadingModal()
    {
        constexpr const char* popupId = "##FrontendLoadingPopup";

        if (m_App.IsLoading() && !ImGui::IsPopupOpen(popupId))
            ImGui::OpenPopup(popupId);

        if (!m_App.IsLoading() && !ImGui::IsPopupOpen(popupId))
            return;

        const float popupWidth = UI::Scale(320.0f);

        ImGui::SetNextWindowSizeConstraints(
            ImVec2(popupWidth, 0.0f),
            ImVec2(popupWidth, UI::Scale(1000.0f)));

        const ImGuiViewport* viewport = ImGui::GetMainViewport();

        ImGui::SetNextWindowPos(
            viewport->GetCenter(),
            ImGuiCond_Always,
            ImVec2(0.5f, 0.5f));

        const UI::PopupStyle popupStyle;

        constexpr ImGuiWindowFlags popupFlags =
            ImGuiWindowFlags_AlwaysAutoResize |
            ImGuiWindowFlags_NoTitleBar |
            ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoSavedSettings;

        if (!ImGui::BeginPopupModal(popupId, nullptr, popupFlags))
            return;

        if (!m_App.IsLoading())
        {
            ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
            return;
        }

        constexpr const char* title = "Loading";
        const float titleWidth = ImGui::CalcTextSize(title).x;
        const float availableWidth = ImGui::GetContentRegionAvail().x;

        ImGui::SetCursorPosX(
            ImGui::GetCursorPosX() +
            (availableWidth - titleWidth) * 0.5f);
        ImGui::TextUnformatted(title);

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        const float spinnerRadius = UI::Scale(12.0f);
        const float spinnerThickness = UI::Scale(2.0f);
        const float spinnerHeight = UI::Scale(32.0f);
        constexpr int spinnerSegments = 24;

        const ImVec2 spinnerStart = ImGui::GetCursorScreenPos();
        const float contentWidth = ImGui::GetContentRegionAvail().x;
        const ImVec2 spinnerCenter(
            spinnerStart.x + contentWidth * 0.5f,
            spinnerStart.y + spinnerHeight * 0.5f);

        ImDrawList* drawList = ImGui::GetWindowDrawList();
        const float startAngle =
            static_cast<float>(ImGui::GetTime()) * 5.0f;
        constexpr float arcLength = IM_PI * 1.55f;

        drawList->PathClear();

        for (int index = 0; index <= spinnerSegments; ++index)
        {
            const float amount =
                static_cast<float>(index) /
                static_cast<float>(spinnerSegments);
            const float angle = startAngle + arcLength * amount;

            drawList->PathLineTo(
                ImVec2(
                    spinnerCenter.x + std::cos(angle) * spinnerRadius,
                    spinnerCenter.y + std::sin(angle) * spinnerRadius));
        }

        drawList->PathStroke(
            ImGui::GetColorU32(ImGuiCol_CheckMark),
            ImDrawFlags_None,
            spinnerThickness);

        ImGui::Dummy(ImVec2(contentWidth, spinnerHeight));
        ImGui::Spacing();

        const bool cancelling = m_App.IsCancellingLoading();

        if (cancelling)
        {
            constexpr const char* text = "Cancelling";
            const float textWidth = ImGui::CalcTextSize(text).x;

            ImGui::SetCursorPosX(
                ImGui::GetCursorPosX() +
                (ImGui::GetContentRegionAvail().x - textWidth) * 0.5f);
            ImGui::TextDisabled("%s", text);
        }
        else
        {
            const std::string_view message = m_App.LoadingText();

            if (!message.empty())
            {
                const float messageWidth = ImGui::CalcTextSize(
                    message.data(),
                    message.data() + message.size()).x;

                if (messageWidth <= ImGui::GetContentRegionAvail().x)
                {
                    ImGui::SetCursorPosX(
                        ImGui::GetCursorPosX() +
                        (ImGui::GetContentRegionAvail().x - messageWidth) * 0.5f);
                    ImGui::TextUnformatted(
                        message.data(),
                        message.data() + message.size());
                }
                else
                {
                    ImGui::PushTextWrapPos(
                        ImGui::GetCursorPosX() +
                        ImGui::GetContentRegionAvail().x);
                    ImGui::TextUnformatted(
                        message.data(),
                        message.data() + message.size());
                    ImGui::PopTextWrapPos();
                }
            }
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        const float buttonHeight = UI::Scale(32.0f);

        ImGui::BeginDisabled(cancelling);

        if (ImGui::Button(
            cancelling ? "Cancelling" : "Cancel",
            ImVec2(ImGui::GetContentRegionAvail().x, buttonHeight)))
        {
            m_App.CancelLoading();
        }

        ImGui::EndDisabled();
        ImGui::EndPopup();
    }

    Application& Frontend::App() noexcept
    {
        return m_App;
    }

    const Application& Frontend::App() const noexcept
    {
        return m_App;
    }
}
