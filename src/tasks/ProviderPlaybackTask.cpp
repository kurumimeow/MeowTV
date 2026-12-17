#include "ProviderPlaybackTask.hpp"
#include "../app/Application.hpp"
#include "../media/Media.hpp"
#include "../player/IPlayer.hpp"
#include "../profiles/Profile.hpp"
#include "../providers/base/IProvider.hpp"
#include <utility>

namespace MeowTV
{
    ProviderPlaybackTask::ProviderPlaybackTask(
        Application& app,
        IProvider& provider,
        std::shared_ptr<Media> media,
        std::string profileId,
        PlaybackTaskMode mode)
        :
        m_App(app),
        m_Provider(provider),
        m_Media(std::move(media)),
        m_ProfileId(std::move(profileId)),
        m_Mode(mode)
    {
    }

    void ProviderPlaybackTask::Execute()
    {
        if (IsCancellationRequested() || !m_Media)
            return;

        // Potentially blocking provider work always happens on FiberPool.
        // For MAG this includes create_link HTTP requests.
        m_ResolvedUrl = m_Provider.BuildPlaybackUrl(*m_Media);
    }

    void ProviderPlaybackTask::Complete()
    {
        if (IsCancellationRequested() || !m_Media)
            return;

        auto& playback = m_App.Playback();

        // Ignore an old task if playback changed while Execute() was running.
        if (playback.Current().get() != m_Media.get())
            return;

        auto* profile = m_App.ProfileSelection().Activated();

        if (!profile || profile->Id != m_ProfileId)
            return;

        PlaybackSource source;
        source.Url = std::move(m_ResolvedUrl);
        source.Repeat =
            m_Media->Type == MediaType::Live
            ? RepeatMode::One
            : RepeatMode::None;

        // MPVPlayer only uses this for automatic logical repeat-one. Manual
        // replay reaches the same Application::ReplayAsync() through Command.
        source.RequestReplay =
            [app = &m_App]() -> bool
            {
                return app->ReplayAsync();
            };

        if (m_Mode == PlaybackTaskMode::Replay)
        {
            // Replay() also receives an empty URL. For live repeat-one it will
            // schedule the existing retry/backoff instead of stopping playback.
            m_App.Player().Replay(std::move(source));
            return;
        }

        // An initial play cannot start without a resolved URL.
        if (source.Url.empty() || !m_App.Player().Play(std::move(source)))
        {
            playback.Stop();
            return;
        }

        playback.SetState(PlaybackState::Opening);
    }
}
