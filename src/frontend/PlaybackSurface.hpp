#pragma once
#include <functional>
#include <imgui.h>

namespace MeowTV
{
    class Application;

    namespace Views
    {
        enum class PlaybackPresentation;

        struct PlaybackSurfaceLayout
        {
            ImVec2 Min{};
            ImVec2 Max{};
            float Rounding = 0.0f;
        };

        // Owns the video rectangle and mpv render lifecycle. Controls/settings
        // can later draw through the overlay callback without moving this
        // timing-sensitive rendering code back into Playback.cpp.
        class PlaybackSurface final
        {
        public:
            using OverlayDrawCallback = std::function<void(const PlaybackSurfaceLayout&)>;

            void Draw(
                Application& app,
                const ImVec2& requestedSize,
                PlaybackPresentation presentation,
                const OverlayDrawCallback& drawOverlay = {});
        };
    }
}
