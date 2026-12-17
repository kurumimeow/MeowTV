#include "PlaybackModel.hpp"
#include <utility>

namespace MeowTV
{
    const std::shared_ptr<Media>& PlaybackModel::Current() const
    {
        return m_Current;
    }

    void PlaybackModel::SetCurrent(std::shared_ptr<Media> media)
    {
        m_Current = std::move(media);
    }

    PlaybackState PlaybackModel::State() const
    {
        return m_State;
    }

    void PlaybackModel::SetState(PlaybackState state)
    {
        m_State = state;
    }

    void PlaybackModel::Play(std::shared_ptr<Media> media)
    {
        m_Current = std::move(media);
        m_State = PlaybackState::Playing;
    }

    void PlaybackModel::Stop()
    {
        m_Current.reset();
        m_State = PlaybackState::Stopped;
    }

    void PlaybackModel::Pause()
    {
        if (m_State == PlaybackState::Playing)
            m_State = PlaybackState::Paused;
    }

    void PlaybackModel::Resume()
    {
        if (m_State == PlaybackState::Paused)
            m_State = PlaybackState::Playing;
    }

    bool PlaybackModel::IsPlaying() const
    {
        return m_State == PlaybackState::Playing;
    }

    bool PlaybackModel::IsPaused() const
    {
        return m_State == PlaybackState::Paused;
    }

    bool PlaybackModel::IsPlaying(const Media* media) const
    {
        return m_Current.get() == media && m_State == PlaybackState::Playing;
    }
}
