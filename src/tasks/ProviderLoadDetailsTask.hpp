#pragma once
#include "IBackgroundTask.hpp"
#include "../core/Types.hpp"
#include "../providers/data/ProviderData.hpp"

namespace MeowTV
{
    class Application;
    class IProvider;
    class Media;

    class ProviderLoadDetailsTask final : public IBackgroundTask
    {
    public:
        ProviderLoadDetailsTask(Application& app, IProvider& provider, const Media& media);

        void Execute() override;
        void Complete() override;

    private:
        Application& m_App;
        IProvider& m_Provider;

        ObjectId m_MediaId{};

        ProviderData m_RequestData;
        ProviderData m_ResultData;

        bool m_Success = false;
    };
}