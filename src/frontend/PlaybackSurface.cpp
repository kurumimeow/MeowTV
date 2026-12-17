#include "PlaybackSurface.hpp"
#include "UI.hpp"
#include "Playback.hpp"
#include "../app/Application.hpp"
#include "../media/Media.hpp"
#include "../player/IPlayer.hpp"
#include <algorithm>
#include <cmath>
#include <string>
#include <imgui.h>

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
    void PlaybackSurface::Draw(
        Application& app,
        const ImVec2& requestedSize,
        PlaybackPresentation presentation,
        const OverlayDrawCallback& drawOverlay)
    {
        const bool fullscreen = presentation == PlaybackPresentation::Fullscreen;
        const bool pictureInPicture = presentation == PlaybackPresentation::PictureInPicture;

        auto& player = app.Player();
        Media* currentMedia = app.Playback().Current().get();

        const ImVec2 size(
            std::max(1.0f, requestedSize.x),
            std::max(1.0f, requestedSize.y));

        player.ResizeVideo(
            std::max(1, static_cast<int>(std::lround(size.x))),
            std::max(1, static_cast<int>(std::lround(size.y))));

        ImGui::PushID(
            fullscreen
                ? "FrontendFullscreenVideoPlayer"
                : pictureInPicture
                    ? "FrontendPictureInPictureVideoPlayer"
                    : "FrontendInlineVideoPlayer");

        ImGui::Dummy(size);

        const ImVec2 videoMin = ImGui::GetItemRectMin();
        const ImVec2 videoMax = ImGui::GetItemRectMax();
        const ImVec2 cursorAfterVideo = ImGui::GetCursorScreenPos();
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        const float rounding = fullscreen ? 0.0f : UI::Scale(10.0f);

        drawList->AddRectFilled(
            videoMin,
            videoMax,
            IM_COL32(2, 5, 10, 255),
            rounding);

        if (player.HasVideoTexture())
        {
            // mpv's OpenGL texture has a bottom-left origin. Flip V when it is
            // submitted to ImGui rather than changing the renderer itself.
            drawList->AddImageRounded(
                static_cast<ImTextureID>(player.VideoTexture()),
                videoMin,
                videoMax,
                ImVec2(0.0f, 1.0f),
                ImVec2(1.0f, 0.0f),
                IM_COL32_WHITE,
                rounding);
        }

        if (!fullscreen && !pictureInPicture)
        {
            drawList->AddRect(
                videoMin,
                videoMax,
                ImGui::GetColorU32(ImGuiCol_Border),
                rounding,
                ImDrawFlags_None,
                UI::Scale(1.0f));
        }

        const PlaybackState state = player.State();
        const bool hasMedia = currentMedia != nullptr;
        const bool playbackActive = hasMedia &&
            state != PlaybackState::Stopped &&
            state != PlaybackState::Ended &&
            state != PlaybackState::Error;

        if (!playbackActive)
        {
            const char* placeholder = hasMedia
                ? StateText(state)
                : "Select an item and press Play";
            const std::string displayText = EllipsizeText(
                placeholder,
                std::max(0.0f, size.x - UI::Scale(20.0f)));
            const ImVec2 textSize = ImGui::CalcTextSize(displayText.c_str());

            drawList->AddText(
                ImVec2(
                    videoMin.x + (size.x - textSize.x) * 0.5f,
                    videoMin.y + (size.y - textSize.y) * 0.5f),
                ImGui::GetColorU32(ImGuiCol_TextDisabled),
                displayText.c_str());
        }
        else if (state == PlaybackState::Opening || state == PlaybackState::Buffering)
        {
            const char* status = StateText(state);
            const std::string displayText = EllipsizeText(
                status,
                std::max(0.0f, size.x - UI::Scale(20.0f)));
            const ImVec2 textSize = ImGui::CalcTextSize(displayText.c_str());

            drawList->AddText(
                ImVec2(
                    videoMin.x + (size.x - textSize.x) * 0.5f,
                    videoMin.y + (size.y - textSize.y) * 0.5f),
                IM_COL32(255, 255, 255, 225),
                displayText.c_str());
        }

        if (drawOverlay)
        {
            drawOverlay(
                PlaybackSurfaceLayout
                {
                    .Min = videoMin,
                    .Max = videoMax,
                    .Rounding = rounding
                });
        }

        ImGui::SetCursorScreenPos(cursorAfterVideo);
        ImGui::Dummy(ImVec2(0.0f, 0.0f));

        // Keep this after all ImGui interaction on the video rectangle. The
        // draw list stores only the texture ID, so the freshly rendered mpv
        // frame is still visible when ImGui submits its OpenGL draw commands.
        player.RenderVideo();

        ImGui::PopID();
    }
}
