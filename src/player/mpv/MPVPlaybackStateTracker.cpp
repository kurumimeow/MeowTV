#include "MPVPlaybackStateTracker.hpp"

namespace MeowTV
{
    void MPVPlaybackStateTracker::Reset()
    {
        m_State = PlaybackState::Stopped;
        m_FileLoaded = false;
        m_Paused = false;
        m_PausedForCache = false;
        m_Seekable = false;
        m_DisplayWidth = 0;
        m_DisplayHeight = 0;
        m_Position = 0.0;
        m_Duration = 0.0;
    }

    void MPVPlaybackStateTracker::OnLoadSubmitted()
    {
        m_FileLoaded = false;
        m_State = PlaybackState::Opening;
    }

    void MPVPlaybackStateTracker::OnFileStart()
    {
        m_FileLoaded = false;
        m_State = PlaybackState::Opening;
        m_PausedForCache = false;
        m_Seekable = false;
        m_Position = 0.0;
        m_Duration = 0.0;
    }

    void MPVPlaybackStateTracker::OnFileLoaded()
    {
        m_FileLoaded = true;
        RefreshState();
    }

    void MPVPlaybackStateTracker::OnSeek()
    {
        if (m_FileLoaded)
            m_State = PlaybackState::Buffering;
    }

    void MPVPlaybackStateTracker::OnPlaybackRestart()
    {
        RefreshState();
    }

    void MPVPlaybackStateTracker::OnEndFile()
    {
        m_FileLoaded = false;
    }

    void MPVPlaybackStateTracker::OnStopCommand()
    {
        m_FileLoaded = false;
        m_State = PlaybackState::Stopped;
        m_PausedForCache = false;
        m_Seekable = false;
        m_DisplayWidth = 0;
        m_DisplayHeight = 0;
        m_Position = 0.0;
        m_Duration = 0.0;
    }

    void MPVPlaybackStateTracker::OnShutdownEvent()
    {
        m_State = PlaybackState::Stopped;
    }

    void MPVPlaybackStateTracker::OnPlayUnpaused()
    {
        // Play() explicitly clears mpv's pause flag before submitting the new
        // load. Keep the cached value in sync without changing the visible
        // state until the load command itself succeeds.
        m_Paused = false;
    }

    void MPVPlaybackStateTracker::OnPauseCommand(bool paused)
    {
        m_Paused = paused;
        m_State = paused ? PlaybackState::Paused : PlaybackState::Playing;
    }

    void MPVPlaybackStateTracker::OnPauseChanged(bool paused)
    {
        m_Paused = paused;
        RefreshState();
    }

    void MPVPlaybackStateTracker::OnPausedForCacheChanged(bool pausedForCache)
    {
        m_PausedForCache = pausedForCache;
        RefreshState();
    }

    void MPVPlaybackStateTracker::OnSeekableChanged(bool seekable)
    {
        m_Seekable = seekable;
    }

    void MPVPlaybackStateTracker::OnPositionChanged(double position)
    {
        m_Position = position;
    }

    void MPVPlaybackStateTracker::OnDurationChanged(double duration)
    {
        m_Duration = duration;
    }

    void MPVPlaybackStateTracker::OnVideoSizeChanged(std::int64_t width, std::int64_t height)
    {
        if (width <= 0 || height <= 0)
            return;

        m_DisplayWidth = width;
        m_DisplayHeight = height;
    }

    void MPVPlaybackStateTracker::SetOpening()
    {
        m_State = PlaybackState::Opening;
    }

    void MPVPlaybackStateTracker::SetStopped()
    {
        m_State = PlaybackState::Stopped;
    }

    void MPVPlaybackStateTracker::SetEnded()
    {
        m_State = PlaybackState::Ended;
    }

    void MPVPlaybackStateTracker::SetError()
    {
        m_State = PlaybackState::Error;
    }

    PlaybackState MPVPlaybackStateTracker::State() const
    {
        return m_State;
    }

    bool MPVPlaybackStateTracker::FileLoaded() const
    {
        return m_FileLoaded;
    }

    bool MPVPlaybackStateTracker::Seekable() const
    {
        return m_Seekable;
    }

    double MPVPlaybackStateTracker::Position() const
    {
        return m_Position;
    }

    double MPVPlaybackStateTracker::Duration() const
    {
        return m_Duration;
    }

    double MPVPlaybackStateTracker::VideoAspectRatio() const
    {
        if (m_DisplayWidth > 0 && m_DisplayHeight > 0)
        {
            return static_cast<double>(m_DisplayWidth) / static_cast<double>(m_DisplayHeight);
        }

        return 16.0 / 9.0;
    }

    void MPVPlaybackStateTracker::RefreshState()
    {
        if (!m_FileLoaded)
            return;

        if (m_PausedForCache)
        {
            m_State = PlaybackState::Buffering;
            return;
        }

        m_State = m_Paused ? PlaybackState::Paused : PlaybackState::Playing;
    }
}
