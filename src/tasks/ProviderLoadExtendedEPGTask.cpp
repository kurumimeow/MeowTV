#include "ProviderLoadExtendedEPGTask.hpp"
#include "../app/Application.hpp"
#include "../profiles/Profile.hpp"
#include "../providers/base/IProvider.hpp"
#include <utility>

namespace MeowTV
{
    ProviderLoadExtendedEPGTask::ProviderLoadExtendedEPGTask(
        Application& app,
        IProvider& provider,
        std::string profileId,
        std::shared_ptr<Media> media)
        :
        m_App(app),
        m_Provider(provider),
        m_ProfileId(std::move(profileId)),
        m_Media(std::move(media))
    {
    }

    void ProviderLoadExtendedEPGTask::Execute()
    {
        if (IsCancellationRequested())
            return;

        if (!m_Media)
            return;

        m_Success = m_Provider.LoadExtendedEPG(*m_Media, m_EPG);
    }

    void ProviderLoadExtendedEPGTask::Complete()
    {
        if (IsCancellationRequested() || !m_Success || !m_Media)
            return;

        auto* profile = m_App.ProfileSelection().Activated();
        if (!profile || profile->Id != m_ProfileId)
            return;

        // The result updates the existing data model. EPGModel's change
        // notification keeps the Guide's cached layout in sync automatically.
        m_App.GetWorkspace().Guide().MergeEPG(*m_Media, m_EPG);
    }
}
