#include "ProviderSearchTask.hpp"
#include "../app/Application.hpp"
#include "../library/ContentBuilder.hpp"
#include "../providers/base/IProvider.hpp"
#include "../workspace/Workspace.hpp"
#include <utility>

namespace MeowTV
{
    ProviderSearchTask::ProviderSearchTask(Application& app, IProvider& provider, std::string query) :
        m_App(app),
        m_Provider(provider),
        m_Query(std::move(query))
    {
    }

    void ProviderSearchTask::Execute()
    {
        if (IsCancellationRequested())
            return;

        m_Success = m_Provider.Search(m_Query, m_Result);
    }

    void ProviderSearchTask::Complete()
    {
        m_App.EndLoading(*this);

        if (IsCancellationRequested() || !m_Success)
            return;

        auto& workspace = m_App.GetWorkspace();

        ContentBuilder builder(workspace.Search().Tree(), workspace.Library());

        if (!builder.Append(RootObjectId, m_Result))
        {
            return;
        }

        workspace.RemoteSearch().Add(m_Result);
    }
}
