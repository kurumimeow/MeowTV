#include "Playback.hpp"
#include "UI.hpp"
#include "../app/Application.hpp"
#include "../media/LibraryItem.hpp"
#include "../media/Media.hpp"
#include "../player/IPlayer.hpp"
#include <algorithm>
#include <cfloat>
#include <string>
#include <vector>

namespace
{
    std::string EllipsizeText(const char* text, float maxWidth)
    {
        if (!text || maxWidth <= 0.0f)
            return {};

        const ImVec2 fullSize = ImGui::CalcTextSize(text);
        if (fullSize.x <= maxWidth)
            return text;

        constexpr const char* ellipsis = "...";
        const float ellipsisWidth = ImGui::CalcTextSize(ellipsis).x;

        if (ellipsisWidth >= maxWidth)
            return ellipsis;

        const std::string source(text);
        std::size_t low = 0;
        std::size_t high = source.size();

        while (low < high)
        {
            const std::size_t mid = low + (high - low + 1) / 2;

            const std::string candidate = source.substr(0, mid) + ellipsis;

            if (ImGui::CalcTextSize(candidate.c_str()).x <= maxWidth)
                low = mid;
            else
                high = mid - 1;
        }

        return source.substr(0, low) + ellipsis;
    }

    const char* StateText(MeowTV::PlaybackState state)
    {
        using MeowTV::PlaybackState;

        switch (state)
        {
        case PlaybackState::Stopped:   return "Stopped";
        case PlaybackState::Opening:   return "Opening";
        case PlaybackState::Buffering: return "Buffering";
        case PlaybackState::Playing:   return "Playing";
        case PlaybackState::Paused:    return "Paused";
        case PlaybackState::Ended:     return "Ended";
        case PlaybackState::Error:     return "Playback error";
        }

        return "Unknown";
    }
}

namespace MeowTV::Views
{
    Playback::Playback(Application& app) :
        m_App(app),
        m_Settings(app),
        m_MediaDetails(app),
        m_PlaybackOverlay(app)
    {
    }

    void Playback::Draw()
    {
        // A temporary ImGui viewport is destroyed at the end of the frame in
        // which we stop drawing it. Activate the main HWND on the following
        // frame so a topmost PiP/fullscreen viewport cannot immediately take
        // focus back after we restore the main window.
        if (m_ActivateMainWindowNextFrame)
        {
            m_ActivateMainWindowNextFrame = false;
            m_App.GetRenderer().GetWindow().BringToFront();
        }

        m_Settings.Update();
        HandleShortcuts();

        if (m_Fullscreen && ImGui::IsKeyPressed(ImGuiKey_Escape))
            SetFullscreen(false);

        DrawHost();
        DrawTemporaryPresentation();
    }

    void Playback::DrawHost()
    {
        const ImGuiWindowFlags flags =
            m_App.Playback().Current()
                ? ImGuiWindowFlags_NoNavInputs
                : ImGuiWindowFlags_None;

        if (!ImGui::Begin("Playback", nullptr, flags))
        {
            ImGui::End();
            return;
        }

        // Capture while the ordinary window is active so detached Playback
        // windows still open fullscreen/PiP on their own monitor.
        m_Presenter.CaptureHostMonitor();

        const bool hadScrollbar = ImGui::GetScrollMaxY() > 0.0f;

        DrawHeader();
        ImGui::Spacing();

        float scrollbarStabilizer = 0.0f;

        // Keep the docked Playback layout reserved while fullscreen or PiP
        // is presented in its own viewport, just as we do for inline playback.
        const float videoWidth = std::max(1.0f, ImGui::GetContentRegionAvail().x);
        const float videoHeight = std::max(UI::Scale(180.0f), videoWidth * 9.0f / 16.0f);
        const ImVec2 videoSize(videoWidth, videoHeight);

        if (m_Fullscreen)
        {
            DrawPresentationPlaceholder(videoSize, "Playing in fullscreen");
        }
        else if (m_PictureInPicture)
        {
            DrawPresentationPlaceholder(videoSize, "Playing in picture-in-picture");
        }
        else
        {
            DrawVideoPlayer(videoSize, PlaybackPresentation::Docked);
        }

        // Keep the docked window from oscillating between scrollbar/no
        // scrollbar as the 16:9 video width changes by one scrollbar.
        // The placeholder occupies the same layout space as inline video.
        if (hadScrollbar)
        {
            const float widthWithoutScrollbar = videoWidth + ImGui::GetStyle().ScrollbarSize;
            const float heightWithoutScrollbar =
                std::max(
                    UI::Scale(180.0f),
                    widthWithoutScrollbar * 9.0f / 16.0f);

            scrollbarStabilizer =
                std::max(
                    0.0f,
                    heightWithoutScrollbar - videoHeight) * 2.0f + UI::Scale(2.0f);
        }

        m_MediaDetails.Draw();
        
        // debug json for currently selected item
        //ImGui::Spacing();
        //ImGui::Separator();
        //DrawDebugJson();

        if (scrollbarStabilizer > 0.0f)
            ImGui::Dummy(ImVec2(0.0f, scrollbarStabilizer));

        ImGui::End();
    }

    void Playback::DrawHeader()
    {
        Media* currentMedia = m_App.Playback().Current().get();

        //ImGui::TextUnformatted("Now Playing");
        //ImGui::Separator();

        if (currentMedia)
        {
            const auto context = m_App.Library().BuildContext(*currentMedia);
            const std::string displayName = context.DisplayName();

            ImGui::TextUnformatted(displayName.c_str());
            ImGui::SameLine();
            ImGui::TextDisabled("(%s)", StateText(m_App.Player().State()));
        }
        else
        {
            ImGui::TextDisabled("Nothing playing.");
        }
    }

    void Playback::DrawDebugJson()
    {
        const auto selectedItem = m_App.GetWorkspace().SelectedItem();

        ImGui::TextUnformatted("Debug JSON");

        const LibraryItem* debugItem = selectedItem.get();

        if (debugItem && debugItem->ProviderData)
        {
            const std::string json = debugItem->ProviderData->Json().dump(4);
            std::vector<char> buffer(json.begin(), json.end());
            buffer.push_back('\0');

            ImGui::InputTextMultiline(
                "##FrontendPlaybackDebugJson",
                buffer.data(),
                buffer.size(),
                ImVec2(-FLT_MIN, UI::Scale(210.0f)),
                ImGuiInputTextFlags_ReadOnly);
        }
        else if (debugItem)
        {
            ImGui::TextDisabled("No provider JSON is available for %s.", debugItem->Name.c_str());
        }
        else
        {
            ImGui::TextDisabled("Select an item to inspect its provider JSON.");
        }
    }

    void Playback::DrawVideoPlayer(const ImVec2& size, PlaybackPresentation presentation)
    {
        m_Surface.Draw(
            m_App,
            size,
            presentation,
            [this, presentation](const PlaybackSurfaceLayout& surface)
            {
                const PlaybackControlsResult controls = m_Controls.Draw(
                    m_App,
                    surface.Min,
                    surface.Max,
                    surface.Rounding,
                    presentation,
                    m_Settings.IsOpen(),
                    m_PlaybackOverlay);

                HandleControls(controls, presentation);
            });
    }

    void Playback::DrawPresentationPlaceholder(const ImVec2& size, const char* message)
    {
        ImGui::Dummy(size);

        const ImVec2 min = ImGui::GetItemRectMin();
        const ImVec2 max = ImGui::GetItemRectMax();
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        const float rounding = UI::Scale(10.0f);

        drawList->AddRectFilled(
            min,
            max,
            IM_COL32(2, 5, 10, 255),
            rounding);
        drawList->AddRect(
            min,
            max,
            ImGui::GetColorU32(ImGuiCol_Border),
            rounding);

        const std::string displayText = EllipsizeText(
            message,
            std::max(0.0f, size.x - UI::Scale(20.0f)));
        const ImVec2 textSize =
            ImGui::CalcTextSize(displayText.c_str());

        drawList->AddText(
            ImVec2(
                min.x + (size.x - textSize.x) * 0.5f,
                min.y + (size.y - textSize.y) * 0.5f),
            ImGui::GetColorU32(ImGuiCol_TextDisabled),
            displayText.c_str());
    }

    void Playback::DrawTemporaryPresentation()
    {
        const auto drawSurface =
            [this](const ImVec2& size, PlaybackPresentation presentation)
            {
                DrawVideoPlayer(size, presentation);
            };

        if (m_Fullscreen)
        {
            if (m_Presenter.DrawFullscreen(drawSurface))
                SetFullscreen(false);
        }
        else if (m_PictureInPicture)
        {
            m_Presenter.DrawPictureInPicture(drawSurface);
        }
    }


    void Playback::HandleControls(
        const PlaybackControlsResult& controls,
        PlaybackPresentation presentation)
    {
        if (controls.TogglePictureInPicture)
        {
            if (presentation == PlaybackPresentation::Fullscreen)
            {
                // This is an intentional temporary-presentation switch.
                // SetPictureInPicture(true) also leaves fullscreen, without
                // briefly activating the main window in between.
                SetPictureInPicture(true);
            }
            else if (presentation == PlaybackPresentation::PictureInPicture)
            {
                SetPictureInPicture(false);
            }
            else
            {
                SetPictureInPicture(true);
            }
        }

        if (controls.ToggleFullscreen)
        {
            SetFullscreen(presentation != PlaybackPresentation::Fullscreen);
        }

        switch (controls.PopupRequest)
        {
        case PlaybackPopupRequest::Subtitles:
            m_Settings.OpenSubtitles();
            break;

        case PlaybackPopupRequest::Main:
            m_Settings.OpenMain();
            break;

        case PlaybackPopupRequest::None:
        default:
            break;
        }

        if (controls.HasPopupPlacement)
        {
            // Keep the popup in the same platform viewport as the playback
            // presentation that opened it. Fullscreen is a topmost secondary
            // HWND, so drawing the popup on the main viewport could place it
            // behind the video window.
            if (ImGuiViewport* playbackViewport = ImGui::GetWindowViewport())
                ImGui::SetNextWindowViewport(playbackViewport->ID);

            ImGui::SetNextWindowPos(
                controls.PopupAnchor,
                ImGuiCond_Always,
                ImVec2(1.0f, 1.0f));

            m_Settings.DrawPopup(controls.PopupMaxHeight);
        }
    }

    void Playback::HandleShortcuts()
    {
        auto& player = m_App.Player();
        const PlaybackState state = player.State();

        if (!m_App.Playback().Current() ||
            state == PlaybackState::Stopped ||
            state == PlaybackState::Ended ||
            state == PlaybackState::Error)
        {
            return;
        }

        const ImGuiIO& io = ImGui::GetIO();

        if (m_Settings.IsOpen() ||
            io.WantTextInput ||
            io.KeyCtrl ||
            io.KeyShift ||
            io.KeyAlt ||
            io.KeySuper ||
            ImGui::IsAnyItemActive())
        {
            return;
        }

        constexpr double seekStep = 10.0;
        constexpr double volumeStep = 5.0;
        bool interacted = false;
        bool volumeChanged = false;

        if (ImGui::IsKeyPressed(ImGuiKey_Space, false) ||
            ImGui::IsKeyPressed(ImGuiKey_K, false))
        {
            if (state == PlaybackState::Paused)
                m_App.Commands().Resume();
            else if (state == PlaybackState::Playing ||
                     state == PlaybackState::Buffering)
                m_App.Commands().Pause();

            interacted = true;
        }

        // Preserve the existing ordering: F changes the effective fullscreen
        // state before P is evaluated below.
        if (ImGui::IsKeyPressed(ImGuiKey_F, false))
        {
            SetFullscreen(!m_Fullscreen);
            interacted = true;
        }

        if (ImGui::IsKeyPressed(ImGuiKey_P, false))
        {
            SetPictureInPicture(!m_PictureInPicture);
            interacted = true;
        }

        if (ImGui::IsKeyPressed(ImGuiKey_M, false))
        {
            player.SetMuted(!player.IsMuted());
            interacted = true;
        }

        if (player.Duration() > 0.0)
        {
            if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow))
            {
                player.SeekRelative(-seekStep);
                interacted = true;
            }

            if (ImGui::IsKeyPressed(ImGuiKey_RightArrow))
            {
                player.SeekRelative(seekStep);
                interacted = true;
            }
        }

        if (ImGui::IsKeyPressed(ImGuiKey_UpArrow))
        {
            player.SetVolume(
                std::clamp(
                    player.Volume() + volumeStep,
                    0.0,
                    100.0));
            volumeChanged = true;
            interacted = true;
        }

        if (ImGui::IsKeyPressed(ImGuiKey_DownArrow))
        {
            player.SetVolume(
                std::clamp(
                    player.Volume() - volumeStep,
                    0.0,
                    100.0));
            volumeChanged = true;
            interacted = true;
        }

        if (volumeChanged)
            m_Controls.NotifyVolumeShortcut();

        if (interacted)
            m_Controls.NotifyInteraction();
    }

    void Playback::SetFullscreen(bool fullscreen)
    {
        if (fullscreen)
        {
            if (m_Fullscreen && !m_PictureInPicture)
                return;

            // Fullscreen is a destination of its own. If it is entered from
            // PiP, PiP must not remain as a hidden previous state that comes
            // back when fullscreen is closed.
            m_ActivateMainWindowNextFrame = false;
            m_PictureInPicture = false;
            m_Fullscreen = true;
            m_Controls.NotifyInteraction();
            return;
        }

        if (!m_Fullscreen)
            return;

        m_Fullscreen = false;
        m_Controls.NotifyInteraction();

        // Leaving fullscreen means returning to the ordinary application
        // window. Defer activation until the fullscreen viewport has actually
        // been removed at the end of this frame.
        m_ActivateMainWindowNextFrame = true;
    }

    void Playback::SetPictureInPicture(bool enabled)
    {
        if (enabled)
        {
            if (m_PictureInPicture && !m_Fullscreen)
                return;

            // Entering PiP is also an explicit presentation switch. This lets
            // the PiP button move directly from fullscreen to PiP without
            // activating the main window between the two temporary windows.
            m_ActivateMainWindowNextFrame = false;
            m_Fullscreen = false;
            m_PictureInPicture = true;
            m_Controls.NotifyInteraction();
            return;
        }

        if (!m_PictureInPicture)
            return;

        m_PictureInPicture = false;
        m_Controls.NotifyInteraction();

        // Exiting PiP always returns to the main application, even when that
        // window is currently minimized or covered by another application.
        // Wait one frame so the topmost PiP viewport is gone before focusing.
        m_ActivateMainWindowNextFrame = true;
    }

    bool Playback::IsFullscreen() const noexcept
    {
        return m_Fullscreen;
    }

    bool Playback::IsPictureInPicture() const noexcept
    {
        return m_PictureInPicture;
    }
}
