#pragma once
#include "../core/Types.hpp"
#include "../subtitles/SubDLProvider.hpp"
#include "../utils/FileDialog.hpp"
#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace MeowTV
{
    class Application;
    class IBackgroundTask;
    struct OnlineSubtitleResult;
    struct PlayerTrack;

    namespace Views
    {
        // Owns the complete subtitle workflow used by PlaybackSettings:
        // local-file upload, track selection and online search/download.
        class PlaybackSubtitles final
        {
        public:
            explicit PlaybackSubtitles(Application& app);

            // Consume a completed native file-dialog result even while the
            // playback-settings popup is closed.
            void Update();

            // Returns true when the online-search page should be opened.
            bool DrawSelectionPage();

            // Returns true after a downloaded subtitle was added and the UI
            // should return to the subtitle-selection page.
            bool DrawOnlineSearchPage();

        private:
            void OpenOnlineSearch(ObjectId mediaId, std::string_view mediaName);
            void StartSearch();
            void StartDownload(const OnlineSubtitleResult& subtitle);

            static std::string TrackLabel(const PlayerTrack& track);
            static std::string ResultLabel(const OnlineSubtitleResult& subtitle);
            static std::string TrimmedQuery(const char* text);

            Application& m_App;
            FileDialog m_FileDialog;
            SubDLProvider m_Provider;

            ObjectId m_MediaId{};
            std::array<char, 256> m_Query{};
            std::vector<OnlineSubtitleResult> m_Results;
            std::shared_ptr<IBackgroundTask> m_Task;

            std::string m_Error;
            std::string m_DownloadingId;

            bool m_Searching = false;
            bool m_Downloading = false;
            bool m_SubtitleAdded = false;
        };
    }
}
