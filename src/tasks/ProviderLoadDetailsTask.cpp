#include "ProviderLoadDetailsTask.hpp"
#include "../app/Application.hpp"
#include "../media/Media.hpp"
#include "../media/MediaLibrary.hpp"
#include "../providers/base/IProvider.hpp"

namespace MeowTV
{
    ProviderLoadDetailsTask::ProviderLoadDetailsTask(Application& app, IProvider& provider, const Media& media) :
        m_App(app),
        m_Provider(provider),
        m_MediaId(media.Id)
    {
        if (media.ProviderData)
        {
            m_RequestData.Json() = media.ProviderData->Json();
        }
    }

    void ProviderLoadDetailsTask::Execute()
    {
        m_Success = m_Provider.LoadDetails(m_RequestData, m_ResultData);
    }

    void ProviderLoadDetailsTask::Complete()
    {
        auto& workspace = m_App.GetWorkspace();

        auto media = workspace.Library().Get<Media>(m_MediaId);

        if (!media)
            return;

        media->DetailsLoading = false;

        if (!m_Success)
            return;

        if (!media->ProviderData)
        {
            media->ProviderData = std::make_unique<ProviderData>();
        }

        media->ProviderData->Json() = std::move(m_ResultData.Json());
        media->DetailsLoaded = true;
    }
}