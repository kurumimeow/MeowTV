#pragma once
#include "PlaybackState.hpp"
#include <memory>

namespace MeowTV
{
    class Media;

    class PlaybackModel
    {
    public:
        const std::shared_ptr<Media>& Current() const;

        PlaybackState State() const;
        void SetCurrent(std::shared_ptr<Media> media);
        void SetState(PlaybackState state);

        void Play(std::shared_ptr<Media> media);
        void Stop();
        void Pause();
        void Resume();

        bool IsPlaying() const;
        bool IsPaused() const;
        bool IsPlaying(const Media* media) const;

    private:
        std::shared_ptr<Media> m_Current;
        PlaybackState m_State = PlaybackState::Stopped;
    };
}
