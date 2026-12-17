#pragma once
#include "IBackgroundTask.hpp"
#include "../search/SearchModel.hpp"
#include "../search/RemoteSearchLibrary.hpp"
#include <string>

namespace MeowTV
{
    class Application;

    class LocalSearchTask final : public IBackgroundTask
    {
    public:
        LocalSearchTask(
            Application& app,
            std::string query,
            BrowserTree::RetiredData retiredTree,
            RemoteSearchLibrary::RetiredItems retiredRemoteItems);

        void Execute() override;
        void Complete() override;

    private:
        Application& m_App;
        std::string m_Query;
        BrowserTree::RetiredData m_RetiredTree;
        RemoteSearchLibrary::RetiredItems m_RetiredRemoteItems;
        SearchModel m_Search;
    };
}
