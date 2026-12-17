#pragma once
#include "IBackgroundTask.hpp"
#include <memory>
#include <string>

namespace MeowTV
{
    class Application;
    class IProvider;
    class Media;

    enum class PlaybackTaskMode
    {
        Play,
        Replay
    };

    class ProviderPlaybackTask final : public IBackgroundTask
    {
    public:
        ProviderPlaybackTask(
            Application& app,
            IProvider& provider,
            std::shared_ptr<Media> media,
            std::string profileId,
            PlaybackTaskMode mode);

        void Execute() override;
        void Complete() override;

    private:
        Application& m_App;
        IProvider& m_Provider;
        std::shared_ptr<Media> m_Media;
        std::string m_ProfileId;
        std::string m_ResolvedUrl;
        PlaybackTaskMode m_Mode;
    };
}
