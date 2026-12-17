#pragma once
#include <imgui.h>

namespace MeowTV
{
    class Application;
    class IPlayer;

    namespace Views
    {
        enum class PlaybackPresentation;
        class PlaybackOverlay;

        enum class PlaybackPopupRequest
        {
            None,
            Main,
            Subtitles
        };

        struct PlaybackControlsResult
        {
            bool ToggleFullscreen = false;
            bool TogglePictureInPicture = false;
            PlaybackPopupRequest PopupRequest = PlaybackPopupRequest::None;

            bool HasPopupPlacement = false;
            ImVec2 PopupAnchor{};
            float PopupMaxHeight = 0.0f;
        };

        // Owns the complete playback overlay: visibility/fading, seek bar,
        // buttons, volume interaction, icon rendering and popup placement.
        // These pieces share layout and transient interaction state, so keeping
        // them together is simpler than a hierarchy of tiny helper classes.
        class PlaybackControls final
        {
        public:
            PlaybackControlsResult Draw(
                Application& app,
                const ImVec2& videoMin,
                const ImVec2& videoMax,
                float rounding,
                PlaybackPresentation presentation,
                bool popupOpen,
                PlaybackOverlay& playbackOverlay);

            void NotifyInteraction();
            void NotifyVolumeShortcut();

        private:
            void DrawPlaybackOverlay(
                PlaybackOverlay& playbackOverlay,
                const ImVec2& videoMin,
                float seekCenterY,
                float alpha);

            bool DrawSeekBar(
                IPlayer& player,
                bool hasMedia,
                const ImVec2& videoMin,
                const ImVec2& videoMax,
                float seekCenterY,
                float horizontalPadding,
                float alpha);

            void DrawControlBar(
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
                PlaybackControlsResult& result);

            void DrawVolume(
                IPlayer& player,
                bool hasMedia,
                const ImVec2& videoMin,
                const ImVec2& videoSize,
                float buttonX,
                float leftXAfterButton,
                float controlsY,
                float seekCenterY,
                float controlSize,
                float alpha);

            bool m_Seeking = false;
            float m_SeekPosition = 0.0f;

            bool m_VideoHoveredLastFrame = false;
            double m_LastControlsInteraction = 0.0;
            float m_ControlsAlpha = 1.0f;

            double m_LastVolumeHover = -100.0;
            double m_LastVolumeShortcut = -100.0;
        };
    }
}
