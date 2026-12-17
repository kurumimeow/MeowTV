#include "ProviderRefreshTask.hpp"
#include <iostream>

namespace MeowTV
{
    ProviderRefreshTask::ProviderRefreshTask(Application& app, IProvider& provider) :
        m_App(app),
        m_Provider(provider)
    {
    }

    void ProviderRefreshTask::Execute()
    {
        std::cout << "Execute\n";

        if (IsCancellationRequested())
            return;

        m_Success = m_Provider.Load(m_Result);
    }

    void ProviderRefreshTask::Complete()
    {
        std::cout << "Complete\n";

        m_App.SetRefreshing(false);
        m_App.EndLoading(*this);

        if (IsCancellationRequested())
        {
            // The workspace was already cleared when activation started.
            // Cancelling therefore leaves no partially loaded profile active.
            m_App.ProfileSelection().Activate(nullptr);
            return;
        }

        if (!m_Success)
        {
            // The previous workspace was already cleared when activation
            // started. A failed load means there is no active profile.
            m_App.ProfileSelection().Activate(nullptr);
            return;
        }

        auto& workspace = m_App.GetWorkspace();
        workspace.Playback().Stop();
        workspace.Builder().Build(m_Result);
        workspace.Browser().Select(workspace.Tree().Root());

        // Load EPG only after the new provider data has been built into the
        // workspace and the refresh loading task has been closed.
        m_App.LoadGuideEPGAsync();
    }
}
