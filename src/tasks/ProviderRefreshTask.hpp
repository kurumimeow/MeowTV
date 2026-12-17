#pragma once
#include "IBackgroundTask.hpp"
#include "../result/ProviderResult.hpp"
#include "../app/Application.hpp"
#include "../providers/base/IProvider.hpp"

namespace MeowTV
{
    class ProviderRefreshTask final : public IBackgroundTask
    {
    public:
        explicit ProviderRefreshTask(Application& app, IProvider& provider);

        void Execute() override;
        void Complete() override;

    private:
        Application& m_App;
        IProvider& m_Provider;
        ProviderResult m_Result;
        bool m_Success = false;
    };
}