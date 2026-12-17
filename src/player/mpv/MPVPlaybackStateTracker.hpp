#pragma once
#include "../PlaybackState.hpp"
#include <cstdint>

namespace MeowTV
{
    class MPVPlaybackStateTracker
    {
    public:
        void Reset();

        void OnLoadSubmitted();
        void OnFileStart();
        void OnFileLoaded();
        void OnSeek();
        void OnPlaybackRestart();
        void OnEndFile();
        void OnStopCommand();
        void OnShutdownEvent();

        void OnPlayUnpaused();
        void OnPauseCommand(bool paused);
        void OnPauseChanged(bool paused);
        void OnPausedForCacheChanged(bool pausedForCache);
        void OnSeekableChanged(bool seekable);
        void OnPositionChanged(double position);
        void OnDurationChanged(double duration);
        void OnVideoSizeChanged(std::int64_t width, std::int64_t height);

        void SetOpening();
        void SetStopped();
        void SetEnded();
        void SetError();

        PlaybackState State() const;
        bool FileLoaded() const;
        bool Seekable() const;
        double Position() const;
        double Duration() const;
        double VideoAspectRatio() const;

    private:
        void RefreshState();

    private:
        PlaybackState m_State = PlaybackState::Stopped;
        bool m_FileLoaded = false;
        bool m_Paused = false;
        bool m_PausedForCache = false;
        bool m_Seekable = false;
        std::int64_t m_DisplayWidth = 0;
        std::int64_t m_DisplayHeight = 0;
        double m_Position = 0.0;
        double m_Duration = 0.0;
    };
}
