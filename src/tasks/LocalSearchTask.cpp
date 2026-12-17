#include "LocalSearchTask.hpp"
#include "ProviderSearchTask.hpp"
#include "../app/Application.hpp"
#include "../profiles/Profile.hpp"
#include <memory>
#include <utility>

namespace MeowTV
{
    LocalSearchTask::LocalSearchTask(
        Application& app,
        std::string query,
        BrowserTree::RetiredData retiredTree,
        RemoteSearchLibrary::RetiredItems retiredRemoteItems) :
        m_App(app),
        m_Query(std::move(query)),
        m_RetiredTree(std::move(retiredTree)),
        m_RetiredRemoteItems(std::move(retiredRemoteItems)),
        m_Search(app.Tree())
    {
    }

    void LocalSearchTask::Execute()
    {
        // Release the detached search tree on the worker instead of the
        // application thread.
        m_RetiredTree = {};
        m_RetiredRemoteItems.clear();

        if (IsCancellationRequested() || m_Query.empty())
            return;

        // Build the search tree on the worker using the existing SearchModel.
        m_Search.Search(m_Query);
    }

    void LocalSearchTask::Complete()
    {
        if (m_Query.empty())
            return;

        if (IsCancellationRequested())
        {
            m_App.EndLoading(*this);
            return;
        }

        auto& search = m_App.Search();
        auto& tree = search.Tree();

        // Transfer the completed tree instead of recreating every result node
        // on the render thread. BrowserTree's move assignment keeps the node
        // addresses stable, so the Parent/Children pointers remain valid.
        tree = std::move(m_Search.Tree());
        search.Browser().Select(tree.Root());

        // MAG also searches the server for items that are not loaded locally.
        auto* profile = m_App.ProfileSelection().Activated();
        if (profile && profile->Type() == ProviderType::MAG)
        {
            auto* provider = m_App.Providers().Get(*profile);
            if (provider)
            {
                auto task = m_App.Tasks().Submit(
                    std::make_unique<ProviderSearchTask>(m_App, *provider, m_Query));

                if (task)
                {
                    // Replace the local-search loading task without closing
                    // the loading popup between local and remote search.
                    m_App.BeginLoading(std::move(task), "Searching server");
                    return;
                }
            }
        }

        m_App.EndLoading(*this);
    }
}
