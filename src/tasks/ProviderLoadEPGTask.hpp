#pragma once
#include "IBackgroundTask.hpp"
#include "../epg/EPGModel.hpp"
#include <memory>
#include <string>

namespace MeowTV
{
    class Application;
    class IProvider;

    class ProviderLoadEPGTask final : public IBackgroundTask
    {
    public:
        ProviderLoadEPGTask(
            Application& app,
            IProvider& provider,
            std::string profileId,
            std::unique_ptr<EPGModel> previousEPG);

        void Execute() override;
        void Complete() override;

    private:
        Application& m_App;
        IProvider& m_Provider;
        std::string m_ProfileId;
        std::unique_ptr<EPGModel> m_PreviousEPG;
        EPGModel m_EPG;
    };
}
