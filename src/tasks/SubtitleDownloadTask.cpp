#include "SubtitleDownloadTask.hpp"
#include <utility>

namespace MeowTV
{
    SubtitleDownloadTask::SubtitleDownloadTask(ISubtitleProvider& provider, OnlineSubtitleResult subtitle, Completion completion) :
        m_Provider(provider),
        m_Subtitle(std::move(subtitle)),
        m_Completion(std::move(completion))
    {
    }

    void SubtitleDownloadTask::Execute()
    {
        if (IsCancellationRequested())
            return;

        m_Paths = m_Provider.Download(m_Subtitle, m_Error);
        m_Success = !m_Paths.empty();
    }

    void SubtitleDownloadTask::Complete()
    {
        if (IsCancellationRequested() || !m_Completion)
            return;

        m_Completion(m_Success, std::move(m_Paths), std::move(m_Error));
    }
}
