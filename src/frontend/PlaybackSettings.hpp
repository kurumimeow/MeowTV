#pragma once
#include "Items.hpp"
#include "PlaybackSubtitles.hpp"
#include <optional>
#include <string>
#include <vector>

namespace MeowTV
{
    class Application;

    namespace Views
    {
        enum class PlaybackSettingsPage
        {
            Main,
            Quality,
            Subtitles,
            OnlineSubtitles,
            Audio,
            PlaybackSpeed,
            Playback,
            SubtitleCustomization,
            Video,
            AspectRatio
        };

        // Owns the playback-settings popup and its declarative page tree.
        // Repeated menu/choice behavior uses Items; one-off controls stay as
        // native ImGui inside ImGuiItem blocks.
        class PlaybackSettings final
        {
        public:
            explicit PlaybackSettings(Application& app);

            void Update();

            void OpenMain();
            void OpenSubtitles();

            void DrawPopup(float maxHeight);
            bool IsOpen() const;

        private:
            struct PageDefinition
            {
                PlaybackSettingsPage Id;
                std::optional<PlaybackSettingsPage> BackPage;
                Page Content;
            };

            Page& AddPage(
                PlaybackSettingsPage id,
                std::string title,
                std::optional<PlaybackSettingsPage> backPage = std::nullopt);

            PageDefinition* FindPage(PlaybackSettingsPage id);
            void Open(PlaybackSettingsPage page);
            void DrawCurrentPage();
            void DrawHeader(const PageDefinition& page);

            void BuildPages();
            void BuildMainPage();
            void BuildQualityPage();
            void BuildSubtitlePages();
            void BuildAudioPage();
            void BuildPlaybackSpeedPage();
            void BuildPlaybackPage();
            void BuildSubtitleCustomizationPage();
            void BuildVideoPages();

            Application& m_App;
            PlaybackSubtitles m_Subtitles;
            PlaybackSettingsPage m_CurrentPage = PlaybackSettingsPage::Main;
            std::vector<PageDefinition> m_Pages;
            bool m_Open = false;
        };
    }
}
