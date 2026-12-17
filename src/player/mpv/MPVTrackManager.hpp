#pragma once
#include "../IPlayer.hpp"
#include <mpv/client.h>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace MeowTV
{
    // Owns mpv audio/subtitle track snapshots and local subtitle bookkeeping.
    // The mpv_handle is borrowed from MPVPlayer and is never destroyed here.
    class MPVTrackManager final
    {
    public:
        void Bind(mpv_handle* handle);

        void ClearTracks();
        void Reset();
        void Refresh(const mpv_node& trackList);

        const std::vector<PlayerTrack>& AudioTracks() const;
        const std::vector<PlayerTrack>& SubtitleTracks() const;

        void SelectAudioTrack(std::int64_t id);
        void SelectSubtitleTrack(std::int64_t id);
        bool AddSubtitleFile(std::string_view path, bool select);

    private:
        void SetTrackProperty(const char* property, std::int64_t id);
        bool IsLocalSubtitle(std::string_view externalFilename) const;

    private:
        mpv_handle* m_Handle{};
        std::vector<PlayerTrack> m_AudioTracks;
        std::vector<PlayerTrack> m_SubtitleTracks;
        std::vector<std::string> m_LocalSubtitlePaths;
    };
}
