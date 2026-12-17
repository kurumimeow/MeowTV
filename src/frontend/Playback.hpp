#pragma once

namespace MeowTV::Views
{
    enum class PlaybackPresentation
    {
        Docked,
        Fullscreen,
        PictureInPicture
    };
}

#include "PlaybackControls.hpp"
#include "PlaybackPresenter.hpp"
#include "PlaybackSettings.hpp"
#include "PlaybackSurface.hpp"
#include "MediaDetailsView.hpp"
#include "PlaybackOverlay.hpp"
#include <imgui.h>

namespace MeowTV
{
    class Application;

    namespace Views
    {
        // Owns the Playback feature itself: the ordinary dockable window,
        // fullscreen/PiP state, player shortcuts and high-level presentation
        // flow. Platform-window details, the mpv surface lifecycle and the
        // playback overlay remain in three focused components.
        class Playback final
        {
        public:
            explicit Playback(Application& app);

            void Draw();

            void SetFullscreen(bool fullscreen);
            void SetPictureInPicture(bool enabled);

            bool IsFullscreen() const noexcept;
            bool IsPictureInPicture() const noexcept;

        private:
            void DrawHost();
            void DrawHeader();
            void DrawDebugJson();
            void DrawVideoPlayer(
                const ImVec2& size,
                PlaybackPresentation presentation);
            void DrawPresentationPlaceholder(const ImVec2& size, const char* message);
            void DrawTemporaryPresentation();
            void HandleControls(
                const PlaybackControlsResult& controls,
                PlaybackPresentation presentation);
            void HandleShortcuts();

            Application& m_App;
            PlaybackPresenter m_Presenter;
            PlaybackSurface m_Surface;
            PlaybackControls m_Controls;
            PlaybackSettings m_Settings;
            MediaDetailsView m_MediaDetails;
            PlaybackOverlay m_PlaybackOverlay;

            bool m_Fullscreen = false;
            bool m_PictureInPicture = false;
            bool m_ActivateMainWindowNextFrame = false;
        };
    }
}
