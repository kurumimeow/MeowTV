#pragma once
#include "IBackgroundTask.hpp"
#include "../result/ProviderResult.hpp"
#include <string>

namespace MeowTV
{
    class Application;
    class IProvider;

    class ProviderSearchTask final : public IBackgroundTask
    {
    public:
        ProviderSearchTask(Application& app, IProvider& provider, std::string query);

        void Execute() override;
        void Complete() override;

    private:
        Application& m_App;
        IProvider& m_Provider;
        std::string m_Query;
        ProviderResult m_Result;
        bool m_Success = false;
    };
}
