#pragma once
#include "IBackgroundTask.hpp"
#include "../epg/EPGModel.hpp"
#include "../media/Media.hpp"
#include <string>

namespace MeowTV
{
    class Application;
    class IProvider;

    class ProviderLoadExtendedEPGTask final : public IBackgroundTask
    {
    public:
        ProviderLoadExtendedEPGTask(
            Application& app,
            IProvider& provider,
            std::string profileId,
            std::shared_ptr<Media> media);

        void Execute() override;
        void Complete() override;

    private:
        Application& m_App;
        IProvider& m_Provider;
        std::string m_ProfileId;
        std::shared_ptr<Media> m_Media;
        EPGModel m_EPG;
        bool m_Success = false;
    };
}
