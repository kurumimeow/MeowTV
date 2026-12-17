#pragma once
#include "IBackgroundTask.hpp"
#include "../browser/BrowserTree.hpp"
#include "../media/Folder.hpp"
#include "../result/ProviderResult.hpp"

namespace MeowTV
{
    class Application;
    class IProvider;

    class ProviderLoadChildrenTask final : public IBackgroundTask
    {
    public:
        ProviderLoadChildrenTask(
            Application& app,
            IProvider& provider,
            const Folder& folder,
            BrowserTree& targetTree);

        void Execute() override;
        void Complete() override;

    private:
        Application& m_App;
        IProvider& m_Provider;
        BrowserTree& m_TargetTree;

        Folder m_Folder;
        ProviderResult m_Result;

        bool m_Success = false;
    };
}