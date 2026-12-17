#include "PlaybackControls.hpp"
#include "Playback.hpp"
#include "PlaybackIconAtlas.hpp"
#include "PlaybackOverlay.hpp"
#include "UI.hpp"
#include "../app/Application.hpp"
#include "../media/LibraryItem.hpp"
#include "../media/Media.hpp"
#include "../player/IPlayer.hpp"
#include "../renderer/OpenGL.hpp"
#include <GL/gl.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace
{
    enum class Icon
    {
        Play = 0,
        Pause,
        Forward10,
        Rewind10,
        VolumeLow,
        VolumeMedium,
        VolumeHigh,
        Muted,
        Subtitles,
        Settings,
        Fullscreen,
        ExitFullscreen,
        PictureInPicture,
        ExitPictureInPicture,
        Stop = 14
    };

    struct IconUv
    {
        ImVec2 Min;
        ImVec2 Max;
    };

    GLuint IconTexture()
    {
        static GLuint texture = 0;
        static bool attempted = false;

        if (texture != 0 || attempted)
            return texture;

        attempted = true;

        constexpr std::size_t pixelCount =
            static_cast<std::size_t>(
                MeowTV::FrontendPlaybackIconAtlas::Width *
                MeowTV::FrontendPlaybackIconAtlas::Height);

        std::vector<std::uint8_t> rgba(pixelCount * 4u);
        for (std::size_t pixel = 0; pixel < pixelCount; ++pixel)
        {
            const std::size_t base = pixel * 4u;
            rgba[base + 0] = 255;
            rgba[base + 1] = 255;
            rgba[base + 2] = 255;
            rgba[base + 3] =
                MeowTV::FrontendPlaybackIconAtlas::Alpha[pixel];
        }

        GLint previousTexture = 0;
        GLint previousUnpackAlignment = 4;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
        glGetIntegerv(GL_UNPACK_ALIGNMENT, &previousUnpackAlignment);

        glGenTextures(1, &texture);
        if (texture == 0)
            return 0;

        glBindTexture(GL_TEXTURE_2D, texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_WRAP_S,
            MeowTV::OpenGL::ClampToEdge);
        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_WRAP_T,
            MeowTV::OpenGL::ClampToEdge);

        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            MeowTV::OpenGL::Rgba8,
            MeowTV::FrontendPlaybackIconAtlas::Width,
            MeowTV::FrontendPlaybackIconAtlas::Height,
            0,
            GL_RGBA,
            GL_UNSIGNED_BYTE,
            rgba.data());

        glPixelStorei(GL_UNPACK_ALIGNMENT, previousUnpackAlignment);
        glBindTexture(
            GL_TEXTURE_2D,
            static_cast<GLuint>(std::max(0, previousTexture)));

        return texture;
    }

    IconUv IconUvCoordinates(Icon icon)
    {
        const int index = static_cast<int>(icon);
        const int column = index % MeowTV::FrontendPlaybackIconAtlas::Columns;
        const int row = index / MeowTV::FrontendPlaybackIconAtlas::Columns;

        const float left =
            static_cast<float>(
                column * MeowTV::FrontendPlaybackIconAtlas::CellSize +
                MeowTV::FrontendPlaybackIconAtlas::Padding) +
            0.5f;
        const float top =
            static_cast<float>(
                row * MeowTV::FrontendPlaybackIconAtlas::CellSize +
                MeowTV::FrontendPlaybackIconAtlas::Padding) +
            0.5f;
        const float right =
            left +
            static_cast<float>(MeowTV::FrontendPlaybackIconAtlas::IconSize) -
            1.0f;
        const float bottom =
            top +
            static_cast<float>(MeowTV::FrontendPlaybackIconAtlas::IconSize) -
            1.0f;

        return
        {
            ImVec2(
                left / static_cast<float>(MeowTV::FrontendPlaybackIconAtlas::Width),
                top / static_cast<float>(MeowTV::FrontendPlaybackIconAtlas::Height)),
            ImVec2(
                right / static_cast<float>(MeowTV::FrontendPlaybackIconAtlas::Width),
                bottom / static_cast<float>(MeowTV::FrontendPlaybackIconAtlas::Height))
        };
    }

    void DrawTooltip(const char* text, const ImVec2& itemMin, const ImVec2& itemMax)
    {
        if (!text || !*text)
            return;

        ImGuiViewport* viewport = ImGui::GetWindowViewport();
        if (!viewport)
            return;

        const float gap = MeowTV::UI::Scale(8.0f);
        const float margin = MeowTV::UI::Scale(6.0f);
        const float rounding = MeowTV::UI::Scale(8.0f);

        const ImVec2 padding(MeowTV::UI::Scale(10.0f), MeowTV::UI::Scale(6.0f));
        const ImVec2 textSize = ImGui::CalcTextSize(text);
        const ImVec2 tooltipSize(
            textSize.x + padding.x * 2.0f,
            textSize.y + padding.y * 2.0f);

        const ImVec2 viewportMin(
            viewport->WorkPos.x + margin,
            viewport->WorkPos.y + margin);
        const ImVec2 viewportMax(
            viewport->WorkPos.x + viewport->WorkSize.x - margin,
            viewport->WorkPos.y + viewport->WorkSize.y - margin);

        float x =
            itemMin.x +
            ((itemMax.x - itemMin.x) - tooltipSize.x) * 0.5f;
        x = std::clamp(
            x,
            viewportMin.x,
            std::max(viewportMin.x, viewportMax.x - tooltipSize.x));

        const float aboveY = itemMin.y - gap - tooltipSize.y;
        const float belowY = itemMax.y + gap;
        float y = aboveY < viewportMin.y ? belowY : aboveY;
        y = std::clamp(
            y,
            viewportMin.y,
            std::max(viewportMin.y, viewportMax.y - tooltipSize.y));

        ImGui::SetNextWindowViewport(viewport->ID);
        ImGui::SetNextWindowPos(ImVec2(x, y), ImGuiCond_Always);
        ImGui::SetNextWindowSize(tooltipSize, ImGuiCond_Always);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, padding);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, rounding);

        if (ImGui::BeginTooltip())
            ImGui::TextUnformatted(text);

        ImGui::EndTooltip();
        ImGui::PopStyleVar(2);
    }

    bool IconButton(
        const char* id,
        Icon icon,
        const ImVec2& size,
        float alpha,
        const char* tooltip = nullptr)
    {
        ImGui::PushID(id);
        const bool clicked = ImGui::InvisibleButton("##OverlayIconButton", size);
        const bool hovered = ImGui::IsItemHovered();
        const bool active = ImGui::IsItemActive();

        const ImVec2 min = ImGui::GetItemRectMin();
        const ImVec2 max = ImGui::GetItemRectMax();
        ImDrawList* drawList = ImGui::GetWindowDrawList();

        const float finalAlpha = std::clamp(
            alpha * ImGui::GetStyle().Alpha,
            0.0f,
            1.0f);

        if (hovered || active)
        {
            const float backgroundAlpha = (active ? 0.22f : 0.12f) * finalAlpha;
            drawList->AddRectFilled(
                min,
                max,
                IM_COL32(
                    255,
                    255,
                    255,
                    static_cast<int>(255.0f * backgroundAlpha)),
                MeowTV::UI::Scale(8.0f));
        }

        if (const GLuint texture = IconTexture(); texture != 0)
        {
            const IconUv uv = IconUvCoordinates(icon);
            const float inset =
                std::max(MeowTV::UI::Scale(5.5f), std::min(size.x, size.y) * 0.16f);

            drawList->AddImage(
                static_cast<ImTextureID>(static_cast<std::uintptr_t>(texture)),
                ImVec2(min.x + inset, min.y + inset),
                ImVec2(max.x - inset, max.y - inset),
                uv.Min,
                uv.Max,
                IM_COL32(
                    255,
                    255,
                    255,
                    static_cast<int>(255.0f * finalAlpha)));
        }

        if (tooltip && hovered)
            DrawTooltip(tooltip, min, max);

        ImGui::PopID();
        return clicked;
    }

    Icon VolumeIcon(double volume, bool muted)
    {
        if (muted)
            return Icon::Muted;
        if (volume < 34.0)
            return Icon::VolumeLow;
        if (volume < 67.0)
            return Icon::VolumeMedium;
        return Icon::VolumeHigh;
    }

    std::string FormatTime(double seconds)
    {
        if (!std::isfinite(seconds) || seconds < 0.0)
            seconds = 0.0;

        const int totalSeconds = static_cast<int>(seconds);
        const int hours = totalSeconds / 3600;
        const int minutes = (totalSeconds % 3600) / 60;
        const int remainingSeconds = totalSeconds % 60;

        char buffer[32]{};
        if (hours > 0)
        {
            std::snprintf(
                buffer,
                sizeof(buffer),
                "%d:%02d:%02d",
                hours,
                minutes,
                remainingSeconds);
        }
        else
        {
            std::snprintf(
                buffer,
                sizeof(buffer),
                "%02d:%02d",
                minutes,
                remainingSeconds);
        }

        return buffer;
    }

    void DrawVideoScrim(
        ImDrawList* drawList,
        const ImVec2& videoMin,
        const ImVec2& videoMax,
        float alpha,
        float rounding)
    {
        constexpr float opacity = 0.22f;
        const int colorAlpha = static_cast<int>(255.0f * opacity * std::clamp(alpha, 0.0f, 1.0f));

        if (colorAlpha <= 0)
            return;

        drawList->AddRectFilled(
            videoMin,
            videoMax,
            IM_COL32(0, 0, 0, colorAlpha),
            rounding);
    }

    void DrawBottomGradient(
        ImDrawList* drawList,
        const ImVec2& videoMin,
        const ImVec2& videoMax,
        float alpha,
        float rounding)
    {
        constexpr int steps = 1000;

        const float videoHeight = std::max(0.0f, videoMax.y - videoMin.y);
        const float gradientHeight = std::min(MeowTV::UI::Scale(155.0f), videoHeight);

        if (gradientHeight <= 0.0f || alpha <= 0.0f)
            return;

        const float startY = videoMax.y - gradientHeight;
        const float cornerRadius = std::clamp(
            rounding,
            0.0f,
            std::min((videoMax.x - videoMin.x) * 0.5f, videoHeight * 0.5f));

        for (int index = 0; index < steps; ++index)
        {
            const float t0 = static_cast<float>(index) / steps;
            const float t1 = static_cast<float>(index + 1) / steps;
            const float y0 = startY + gradientHeight * t0;
            const float y1 = startY + gradientHeight * t1;
            const float t = (t0 + t1) * 0.5f;
            const float opacity = std::clamp(
                alpha * (0.04f + 0.78f * t * t),
                0.0f,
                1.0f);

            float horizontalInset = 0.0f;
            if (cornerRadius > 0.0f)
            {
                const float distanceFromBottom = videoMax.y - y1;
                if (distanceFromBottom < cornerRadius)
                {
                    const float circleY = cornerRadius - distanceFromBottom;
                    const float inside = std::max(
                        0.0f,
                        cornerRadius * cornerRadius - circleY * circleY);
                    horizontalInset = cornerRadius - std::sqrt(inside);
                }
            }

            drawList->AddRectFilled(
                ImVec2(videoMin.x + horizontalInset, y0),
                ImVec2(videoMax.x - horizontalInset, y1),
                IM_COL32(
                    0,
                    0,
                    0,
                    static_cast<int>(255.0f * opacity)));
        }
    }
}

namespace MeowTV::Views
{
    PlaybackControlsResult PlaybackControls::Draw(
        Application& app,
        const ImVec2& videoMin,
        const ImVec2& videoMax,
        float rounding,
        PlaybackPresentation presentation,
        bool popupOpen,
        PlaybackOverlay& playbackOverlay)
    {
        PlaybackControlsResult result{};

        auto& player = app.Player();
        Media* currentMedia = app.Playback().Current().get();
        const PlaybackState state = player.State();
        const bool hasMedia = currentMedia != nullptr;
        const bool playbackActive = hasMedia &&
            state != PlaybackState::Stopped &&
            state != PlaybackState::Ended &&
            state != PlaybackState::Error;

        const ImVec2 size(
            std::max(1.0f, videoMax.x - videoMin.x),
            std::max(1.0f, videoMax.y - videoMin.y));
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        const ImGuiIO& io = ImGui::GetIO();

        const bool surfaceHovered =
            ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) &&
            ImGui::IsMouseHoveringRect(videoMin, videoMax, true);
        const bool mouseMoved =
            std::abs(io.MouseDelta.x) > 0.01f ||
            std::abs(io.MouseDelta.y) > 0.01f;
        const bool interacted =
            surfaceHovered &&
            (mouseMoved ||
                 ImGui::IsMouseClicked(ImGuiMouseButton_Left) ||
                 std::abs(io.MouseWheel) > 0.01f ||
                 std::abs(io.MouseWheelH) > 0.01f);

        if ((surfaceHovered && !m_VideoHoveredLastFrame) || interacted)
            m_LastControlsInteraction = ImGui::GetTime();
        m_VideoHoveredLastFrame = surfaceHovered;

        if (surfaceHovered &&
            io.MousePos.y < videoMax.y - UI::Scale(120.0f) &&
            ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
        {
            result.ToggleFullscreen = true;
        }

        const bool forceControls =
            !playbackActive ||
            state == PlaybackState::Paused ||
            state == PlaybackState::Opening ||
            state == PlaybackState::Buffering ||
            popupOpen;
        const bool recentlyInteracted =
            ImGui::GetTime() - m_LastControlsInteraction < 2.7;
        const float targetAlpha =
            (forceControls || recentlyInteracted) ? 1.0f : 0.0f;
        const float fadeSpeed =
            targetAlpha > m_ControlsAlpha ? 8.0f : 3.2f;

        m_ControlsAlpha +=
            (targetAlpha - m_ControlsAlpha) * std::min(1.0f, io.DeltaTime * fadeSpeed);

        // The fullscreen presentation is a dedicated secondary viewport.
        // When it is created without mouse movement, ImGui can retain the
        // previous viewport's hover state until the next WM_MOUSEMOVE. The
        // fullscreen surface covers its viewport, so do not require the stale
        // surfaceHovered result before requesting the hidden cursor.
        const bool cursorSurfaceActive =
            surfaceHovered ||
            presentation == PlaybackPresentation::Fullscreen;
        const bool hideCursor =
            cursorSurfaceActive &&
            playbackActive &&
            !forceControls &&
            !recentlyInteracted &&
            m_ControlsAlpha < 0.05f;

        if (hideCursor)
            ImGui::SetMouseCursor(ImGuiMouseCursor_None);

        if (m_ControlsAlpha <= 0.02f)
            return result;

        const float alpha = std::clamp(m_ControlsAlpha, 0.0f, 1.0f);

        ImGui::PushClipRect(videoMin, videoMax, true);
        if (playbackActive)
        {
            DrawVideoScrim(
                drawList,
                videoMin,
                videoMax,
                alpha,
                rounding);
        }

        DrawBottomGradient(
            drawList,
            videoMin,
            videoMax,
            alpha,
            rounding);

        if (currentMedia)
        {
            const auto context = app.Library().BuildContext(*currentMedia);
            const std::string displayName = context.DisplayName();

            drawList->AddText(
                ImVec2(
                    videoMin.x + UI::Scale(18.0f),
                    videoMin.y + UI::Scale(16.0f)),
                IM_COL32(
                    255,
                    255,
                    255,
                    static_cast<int>(255.0f * alpha)),
                displayName.c_str());
        }

        const float horizontalPadding = UI::Scale(24.0f);
        const bool compactControls = size.x < UI::Scale(620.0f);
        const float controlSize = UI::Scale(compactControls ? 38.0f : 42.0f);
        const float controlSpacing = UI::Scale(compactControls ? 2.0f : 4.0f);
        const float controlsY = videoMax.y - controlSize - UI::Scale(10.0f);
        const float seekCenterY = controlsY - UI::Scale(17.0f);

        const bool canSeek = DrawSeekBar(
            player,
            hasMedia,
            videoMin,
            videoMax,
            seekCenterY,
            horizontalPadding,
            alpha);

        DrawControlBar(
            app,
            videoMin,
            videoMax,
            controlsY,
            seekCenterY,
            horizontalPadding,
            controlSize,
            controlSpacing,
            alpha,
            hasMedia,
            canSeek,
            presentation,
            result);

        DrawPlaybackOverlay(
            playbackOverlay,
            videoMin,
            seekCenterY,
            alpha);

        ImGui::PopClipRect();
        return result;
    }


    void PlaybackControls::DrawPlaybackOverlay(
        PlaybackOverlay& playbackOverlay,
        const ImVec2& videoMin,
        float seekCenterY,
        float alpha)
    {
        const float posterHeight = UI::Scale(135.0f);
        const float gapAboveSeekBar = UI::Scale(12.0f);
        const float surfacePadding = UI::Scale(12.0f);

        const float overlayY = std::max(
            videoMin.y + surfacePadding,
            seekCenterY - posterHeight - gapAboveSeekBar);

        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, alpha);
        ImGui::SetCursorScreenPos(ImVec2(videoMin.x + UI::Scale(18.0f), overlayY));
        playbackOverlay.Draw();
        ImGui::PopStyleVar();
    }

    bool PlaybackControls::DrawSeekBar(
        IPlayer& player,
        bool hasMedia,
        const ImVec2& videoMin,
        const ImVec2& videoMax,
        float seekCenterY,
        float horizontalPadding,
        float alpha)
    {
        const ImGuiIO& io = ImGui::GetIO();
        ImDrawList* drawList = ImGui::GetWindowDrawList();

        const double duration = player.Duration();
        const double position = player.Position();
        const bool canSeek = hasMedia && duration > 0.0;

        if (!m_Seeking)
            m_SeekPosition = static_cast<float>(position);

        const float seekHitHeight = UI::Scale(14.0f);
        const double displayedPosition =
            m_Seeking ? static_cast<double>(m_SeekPosition) : position;
        const std::string timeText =
            FormatTime(displayedPosition) + " / " +
            (duration > 0.0 ? FormatTime(duration) : "00:00");
        const ImVec2 timeSize = ImGui::CalcTextSize(timeText.c_str());

        const float seekLeft = videoMin.x + horizontalPadding;
        const float seekRight = std::max(
            seekLeft + UI::Scale(50.0f),
            videoMax.x - horizontalPadding - timeSize.x - UI::Scale(16.0f));
        const float seekWidth = std::max(UI::Scale(50.0f), seekRight - seekLeft);

        ImGui::SetCursorScreenPos(
            ImVec2(
                seekLeft,
                seekCenterY - seekHitHeight * 0.5f));
        ImGui::BeginDisabled(!canSeek);
        ImGui::InvisibleButton("##VideoSeek", ImVec2(seekWidth, seekHitHeight));

        const bool seekHovered = ImGui::IsItemHovered();
        const bool seekActive = ImGui::IsItemActive();

        if (canSeek && seekActive)
        {
            const float ratio = std::clamp(
                (io.MousePos.x - seekLeft) / seekWidth,
                0.0f,
                1.0f);
            m_SeekPosition = ratio * static_cast<float>(duration);
            m_Seeking = true;
            m_LastControlsInteraction = ImGui::GetTime();
        }

        if (m_Seeking && ImGui::IsItemDeactivated())
        {
            player.SeekAbsolute(m_SeekPosition);
            m_Seeking = false;
        }
        ImGui::EndDisabled();

        const float progress =
            duration > 0.0
                ? std::clamp(
                    m_SeekPosition / static_cast<float>(duration),
                    0.0f,
                    1.0f)
                : 0.0f;

        // Snap the thin track to physical pixel boundaries. Fractional
        // coordinates combined with a sub-pixel corner radius can produce
        // uneven antialiasing as the playback area is resized.
        const float trackHeight = std::max(1.0f, std::round(UI::Scale(2.5f)));
        const float trackLeft = std::round(seekLeft);
        const float trackRight = std::round(seekLeft + seekWidth);
        const float trackTop = std::round(seekCenterY - trackHeight * 0.5f);
        const float trackCenterY = trackTop + trackHeight * 0.5f;
        const float trackWidth = std::max(1.0f, trackRight - trackLeft);
        const ImU32 trackColor = IM_COL32(
            255,
            255,
            255,
            static_cast<int>(80.0f * alpha));
        const ImVec4& activeGrab = ImGui::GetStyleColorVec4(ImGuiCol_SliderGrabActive);
        const ImU32 progressColor = ImGui::GetColorU32(
            ImVec4(
                activeGrab.x,
                activeGrab.y,
                activeGrab.z,
                alpha));

        drawList->AddRectFilled(
            ImVec2(trackLeft, trackTop),
            ImVec2(trackLeft + trackWidth, trackTop + trackHeight),
            trackColor,
            trackHeight * 0.5f);

        const float progressX = trackLeft + trackWidth * progress;
        if (progress > 0.0f)
        {
            drawList->AddRectFilled(
                ImVec2(trackLeft, trackTop),
                ImVec2(progressX, trackTop + trackHeight),
                progressColor,
                trackHeight * 0.5f);
        }

        drawList->AddCircleFilled(
            ImVec2(progressX, trackCenterY),
            UI::Scale((seekHovered || seekActive) ? 6.0f : 5.0f),
            IM_COL32(
                255,
                255,
                255,
                static_cast<int>(255.0f * alpha)),
            18);

        drawList->AddText(
            ImVec2(
                videoMax.x - horizontalPadding - timeSize.x,
                seekCenterY - timeSize.y * 0.5f),
            IM_COL32(
                255,
                255,
                255,
                static_cast<int>(235.0f * alpha)),
            timeText.c_str());

        // Show the time at the pointer while hovering or dragging the seek bar.
        if (canSeek && alpha > 0.05f && (seekHovered || seekActive))
        {
            const float pointerX = std::clamp(
                io.MousePos.x,
                seekLeft,
                seekLeft + seekWidth);
            const float pointerRatio = std::clamp(
                (pointerX - seekLeft) / seekWidth,
                0.0f,
                1.0f);
            const double previewPosition = seekActive
                ? static_cast<double>(m_SeekPosition)
                : pointerRatio * duration;
            const std::string previewText = FormatTime(previewPosition);

            const ImVec2 markerMin(pointerX, trackTop);
            const ImVec2 markerMax(pointerX, trackTop + trackHeight);
            DrawTooltip(previewText.c_str(), markerMin, markerMax);
        }

        return canSeek;
    }

    void PlaybackControls::DrawControlBar(
        Application& app,
        const ImVec2& videoMin,
        const ImVec2& videoMax,
        float controlsY,
        float seekCenterY,
        float horizontalPadding,
        float controlSize,
        float controlSpacing,
        float alpha,
        bool hasMedia,
        bool canSeek,
        PlaybackPresentation presentation,
        PlaybackControlsResult& result)
    {
        const bool fullscreen = presentation == PlaybackPresentation::Fullscreen;
        const bool pictureInPicture = presentation == PlaybackPresentation::PictureInPicture;

        const auto selectedItem = app.GetWorkspace().SelectedItem();

        auto& player = app.Player();
        const PlaybackState state = player.State();

        const bool selectedPlayable = selectedItem &&
            selectedItem->ItemType() == LibraryItemType::Media &&
            static_cast<const Media*>(selectedItem.get())->IsPlayable();
        const bool playbackActive = hasMedia &&
            state != PlaybackState::Stopped &&
            state != PlaybackState::Ended &&
            state != PlaybackState::Error;
        const ImVec2 size(
            std::max(1.0f, videoMax.x - videoMin.x),
            std::max(1.0f, videoMax.y - videoMin.y));

        auto markInteraction = [this]()
        {
            m_LastControlsInteraction = ImGui::GetTime();
        };

        float leftX = videoMin.x + horizontalPadding;
        auto nextLeft = [&]()
        {
            const float x = leftX;
            leftX += controlSize + controlSpacing;
            return x;
        };

        ImGui::SetCursorScreenPos(ImVec2(nextLeft(), controlsY));
        if (state == PlaybackState::Paused)
        {
            if (IconButton(
                "Play",
                Icon::Play,
                ImVec2(controlSize, controlSize),
                alpha,
                "Play"))
            {
                app.Commands().Resume();
                markInteraction();
            }
        }
        else if (playbackActive)
        {
            if (IconButton(
                "Pause",
                Icon::Pause,
                ImVec2(controlSize, controlSize),
                alpha,
                "Pause"))
            {
                app.Commands().Pause();
                markInteraction();
            }
        }
        else
        {
            ImGui::BeginDisabled(!hasMedia && !selectedPlayable);
            if (IconButton(
                "Play",
                Icon::Play,
                ImVec2(controlSize, controlSize),
                alpha,
                "Play"))
            {
                if (hasMedia)
                    app.Commands().Replay();
                else
                    app.Commands().Play();
                markInteraction();
            }
            ImGui::EndDisabled();
        }

        if (size.x >= UI::Scale(460.0f))
        {
            ImGui::SetCursorScreenPos(ImVec2(nextLeft(), controlsY));
            ImGui::BeginDisabled(!hasMedia);
            if (IconButton(
                "Stop",
                Icon::Stop,
                ImVec2(controlSize, controlSize),
                alpha,
                "Stop"))
            {
                app.Commands().Stop();
                markInteraction();
            }
            ImGui::EndDisabled();
        }

        if (size.x >= UI::Scale(460.0f))
        {
            ImGui::SetCursorScreenPos(ImVec2(nextLeft(), controlsY));
            ImGui::BeginDisabled(!canSeek);
            if (IconButton(
                "Rewind10",
                Icon::Rewind10,
                ImVec2(controlSize, controlSize),
                alpha,
                "Backward 10 seconds"))
            {
                player.SeekRelative(-10.0);
                markInteraction();
            }
            ImGui::EndDisabled();

            ImGui::SetCursorScreenPos(ImVec2(nextLeft(), controlsY));
            ImGui::BeginDisabled(!canSeek);
            if (IconButton(
                "Forward10",
                Icon::Forward10,
                ImVec2(controlSize, controlSize),
                alpha,
                "Forward 10 seconds"))
            {
                player.SeekRelative(10.0);
                markInteraction();
            }
            ImGui::EndDisabled();
        }

        const float volumeButtonX = nextLeft();
        DrawVolume(
            player,
            hasMedia,
            videoMin,
            size,
            volumeButtonX,
            leftX,
            controlsY,
            seekCenterY,
            controlSize,
            alpha);

        const bool showSubtitles = size.x >= UI::Scale(460.0f);
        const bool showFullscreen = size.x >= UI::Scale(460.0f);
        const int rightButtonCount =
            (showSubtitles ? 1 : 0) +
            2 +
            (showFullscreen ? 1 : 0);
        const float rightControlsWidth =
            rightButtonCount * controlSize +
            (rightButtonCount - 1) * controlSpacing;
        float rightX = videoMax.x - horizontalPadding - rightControlsWidth;

        if (showSubtitles)
        {
            ImGui::SetCursorScreenPos(ImVec2(rightX, controlsY));
            ImGui::BeginDisabled(!hasMedia);
            if (IconButton(
                "Subtitles",
                Icon::Subtitles,
                ImVec2(controlSize, controlSize),
                alpha,
                "Subtitles"))
            {
                result.PopupRequest = PlaybackPopupRequest::Subtitles;
                markInteraction();
            }
            ImGui::EndDisabled();
            rightX += controlSize + controlSpacing;
        }

        ImGui::SetCursorScreenPos(ImVec2(rightX, controlsY));
        ImGui::BeginDisabled(!hasMedia);
        if (IconButton(
            "Settings",
            Icon::Settings,
            ImVec2(controlSize, controlSize),
            alpha,
            "Settings"))
        {
            result.PopupRequest = PlaybackPopupRequest::Main;
            markInteraction();
        }
        ImGui::EndDisabled();
        rightX += controlSize + controlSpacing;

        ImGui::SetCursorScreenPos(ImVec2(rightX, controlsY));
        ImGui::BeginDisabled(!hasMedia);
        if (IconButton(
            "PictureInPicture",
            pictureInPicture
                ? Icon::ExitPictureInPicture
                : Icon::PictureInPicture,
            ImVec2(controlSize, controlSize),
            alpha,
            pictureInPicture
                ? "Exit picture in picture"
                : "Picture in picture"))
        {
            result.TogglePictureInPicture = true;
            markInteraction();
        }
        ImGui::EndDisabled();
        rightX += controlSize + controlSpacing;

        if (showFullscreen)
        {
            ImGui::SetCursorScreenPos(ImVec2(rightX, controlsY));
            ImGui::BeginDisabled(!hasMedia);
            if (IconButton(
                "Fullscreen",
                fullscreen ? Icon::ExitFullscreen : Icon::Fullscreen,
                ImVec2(controlSize, controlSize),
                alpha,
                fullscreen ? "Exit fullscreen" : "Fullscreen"))
            {
                result.ToggleFullscreen = true;
                markInteraction();
            }
            ImGui::EndDisabled();
        }

        const float popupMargin = UI::Scale(8.0f);
        result.HasPopupPlacement = true;
        result.PopupAnchor = ImVec2(
            videoMax.x - popupMargin,
            controlsY - popupMargin);
        result.PopupMaxHeight = std::max(
            1.0f,
            result.PopupAnchor.y - (videoMin.y + popupMargin));
    }

    void PlaybackControls::DrawVolume(
        IPlayer& player,
        bool hasMedia,
        const ImVec2& videoMin,
        const ImVec2& size,
        float buttonX,
        float leftXAfterButton,
        float controlsY,
        float seekCenterY,
        float controlSize,
        float alpha)
    {
        const bool compactControls = size.x < UI::Scale(620.0f);
        const bool canShowVolumeSlider = size.x >= UI::Scale(560.0f);
        const bool shortcutVisible = ImGui::GetTime() - m_LastVolumeShortcut < 1.0;

        ImGui::SetCursorScreenPos(ImVec2(buttonX, controlsY));
        ImGui::BeginDisabled(!hasMedia);

        const double currentVolume = player.Volume();
        const bool muted = player.IsMuted();
        const bool muteClicked = IconButton(
            "Mute",
            VolumeIcon(currentVolume, muted),
            ImVec2(controlSize, controlSize),
            alpha,
            muted ? "Unmute" : "Mute");
        const bool volumeIconHovered = ImGui::IsItemHovered();

        if (muteClicked)
        {
            player.SetMuted(!player.IsMuted());
            m_LastControlsInteraction = ImGui::GetTime();
        }
        ImGui::EndDisabled();

        const double now = ImGui::GetTime();
        const ImGuiIO& io = ImGui::GetIO();
        if (volumeIconHovered)
        {
            ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);

            if (hasMedia && std::abs(io.MouseWheel) > 0.01f)
            {
                const double volume =
                    std::clamp(
                        player.Volume() + static_cast<double>(io.MouseWheel) * 5.0,
                        0.0,
                        100.0);
                player.SetVolume(volume);
                m_LastVolumeHover = now;
                m_LastControlsInteraction = now;
            }
        }

        if (volumeIconHovered)
        {
            m_LastVolumeHover = now;
            m_LastControlsInteraction = now;
        }

        const bool showVolumeSlider =
            canShowVolumeSlider &&
            hasMedia &&
            (volumeIconHovered ||
             now - m_LastVolumeHover < 0.45 ||
             shortcutVisible);

        ImDrawList* drawList = ImGui::GetWindowDrawList();

        if (showVolumeSlider)
        {
            const float volumeWidth = UI::Scale(compactControls ? 76.0f : 92.0f);
            const float volumeHeight = UI::Scale(22.0f);
            const float volumeX = leftXAfterButton + UI::Scale(4.0f);
            const float volumeY = controlsY + (controlSize - volumeHeight) * 0.5f;

            float volume = static_cast<float>(player.Volume());
            constexpr float volumeWheelStep = 5.0f;
            const float valueGap = UI::Scale(9.0f);

            ImGui::SetCursorScreenPos(ImVec2(volumeX, volumeY));
            ImGui::InvisibleButton(
                "##OverlayVolume",
                ImVec2(volumeWidth, volumeHeight));
            ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);

            const bool volumeActive = ImGui::IsItemActive();
            const bool volumeHovered = ImGui::IsItemHovered();

            if (volumeHovered || volumeActive)
            {
                m_LastVolumeHover = now;
                m_LastControlsInteraction = now;
            }

            if (volumeActive)
            {
                volume = std::clamp(
                    (io.MousePos.x - volumeX) / volumeWidth,
                    0.0f,
                    1.0f) * 100.0f;
                player.SetVolume(volume);
            }

            if (volumeHovered && std::abs(io.MouseWheel) > 0.01f)
            {
                volume = std::clamp(
                    volume + io.MouseWheel * volumeWheelStep,
                    0.0f,
                    100.0f);
                player.SetVolume(volume);
                m_LastVolumeHover = now;
                m_LastControlsInteraction = now;
            }

            char volumeText[16]{};
            std::snprintf(
                volumeText,
                sizeof(volumeText),
                "%.0f%%",
                volume);
            const ImVec2 volumeTextSize = ImGui::CalcTextSize(volumeText);
            const float volumeRatio = std::clamp(volume / 100.0f, 0.0f, 1.0f);
            const float volumeCenterY = volumeY + volumeHeight * 0.5f;
            const float volumeTrackHeight = UI::Scale(3.0f);

            drawList->AddRectFilled(
                ImVec2(
                    volumeX,
                    volumeCenterY - volumeTrackHeight * 0.5f),
                ImVec2(
                    volumeX + volumeWidth,
                    volumeCenterY + volumeTrackHeight * 0.5f),
                IM_COL32(
                    255,
                    255,
                    255,
                    static_cast<int>(80.0f * alpha)),
                volumeTrackHeight * 0.5f);
            drawList->AddRectFilled(
                ImVec2(
                    volumeX,
                    volumeCenterY - volumeTrackHeight * 0.5f),
                ImVec2(
                    volumeX + volumeWidth * volumeRatio,
                    volumeCenterY + volumeTrackHeight * 0.5f),
                IM_COL32(
                    255,
                    255,
                    255,
                    static_cast<int>(235.0f * alpha)),
                volumeTrackHeight * 0.5f);
            drawList->AddCircleFilled(
                ImVec2(
                    volumeX + volumeWidth * volumeRatio,
                    volumeCenterY),
                UI::Scale(volumeHovered || volumeActive ? 5.5f : 4.5f),
                IM_COL32(
                    255,
                    255,
                    255,
                    static_cast<int>(255.0f * alpha)),
                16);
            drawList->AddText(
                ImVec2(
                    volumeX + volumeWidth + valueGap,
                    volumeCenterY - volumeTextSize.y * 0.5f),
                IM_COL32(
                    255,
                    255,
                    255,
                    static_cast<int>(235.0f * alpha)),
                volumeText);
        }

        if (!canShowVolumeSlider && hasMedia && shortcutVisible)
        {
            const float osdWidth = std::clamp(
                size.x * 0.42f,
                UI::Scale(100.0f),
                UI::Scale(170.0f));
            const float osdX =
                videoMin.x + (size.x - osdWidth) * 0.5f;
            const float osdCenterY = seekCenterY - UI::Scale(24.0f);
            const float osdTrackHeight = UI::Scale(3.0f);
            const float volumeRatio = std::clamp(
                static_cast<float>(player.Volume() / 100.0),
                0.0f,
                1.0f);

            drawList->AddRectFilled(
                ImVec2(
                    osdX,
                    osdCenterY - osdTrackHeight * 0.5f),
                ImVec2(
                    osdX + osdWidth,
                    osdCenterY + osdTrackHeight * 0.5f),
                IM_COL32(
                    255,
                    255,
                    255,
                    static_cast<int>(80.0f * alpha)),
                osdTrackHeight * 0.5f);
            drawList->AddRectFilled(
                ImVec2(
                    osdX,
                    osdCenterY - osdTrackHeight * 0.5f),
                ImVec2(
                    osdX + osdWidth * volumeRatio,
                    osdCenterY + osdTrackHeight * 0.5f),
                IM_COL32(
                    255,
                    255,
                    255,
                    static_cast<int>(235.0f * alpha)),
                osdTrackHeight * 0.5f);
            drawList->AddCircleFilled(
                ImVec2(
                    osdX + osdWidth * volumeRatio,
                    osdCenterY),
                UI::Scale(4.5f),
                IM_COL32(
                    255,
                    255,
                    255,
                    static_cast<int>(255.0f * alpha)),
                16);
        }
    }

    void PlaybackControls::NotifyInteraction()
    {
        m_LastControlsInteraction = ImGui::GetTime();
    }

    void PlaybackControls::NotifyVolumeShortcut()
    {
        m_LastVolumeShortcut = ImGui::GetTime();
    }
}
