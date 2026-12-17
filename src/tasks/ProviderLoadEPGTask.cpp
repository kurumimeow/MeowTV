#include "ProviderLoadEPGTask.hpp"
#include "../app/Application.hpp"
#include "../profiles/Profile.hpp"
#include "../providers/base/IProvider.hpp"
#include "../guide/GuideModel.hpp"
#include "../workspace/Workspace.hpp"
#include <utility>

namespace MeowTV
{
    ProviderLoadEPGTask::ProviderLoadEPGTask(
        Application& app,
        IProvider& provider,
        std::string profileId,
        std::unique_ptr<EPGModel> previousEPG)
        :
        m_App(app),
        m_Provider(provider),
        m_ProfileId(std::move(profileId)),
        m_PreviousEPG(std::move(previousEPG))
    {
    }

    void ProviderLoadEPGTask::Execute()
    {
        // Destroy the previous full EPG on the worker, not on the render
        // thread. Its program lists and provider metadata can be large.
        m_PreviousEPG.reset();

        if (IsCancellationRequested())
            return;

        m_Provider.LoadEPG(m_EPG);
    }

    void ProviderLoadEPGTask::Complete()
    {
        m_App.EndLoading(*this);

        auto& guide = m_App.GetWorkspace().Guide();

        if (IsCancellationRequested())
            return;

        auto* profile = m_App.ProfileSelection().Activated();

        if (!profile || profile->Id != m_ProfileId)
            return;

        // GuideModel preserves any extended EPG entries that arrived while
        // this full refresh was running before it installs the new model.
        guide.SetEPG(std::move(m_EPG));
    }
}
