#include "SubtitleSearchTask.hpp"
#include <utility>

namespace MeowTV
{
    SubtitleSearchTask::SubtitleSearchTask(ISubtitleProvider& provider, std::string query, Completion completion) :
        m_Provider(provider),
        m_Query(std::move(query)),
        m_Completion(std::move(completion))
    {
    }

    void SubtitleSearchTask::Execute()
    {
        if (IsCancellationRequested())
            return;

        m_Success = m_Provider.Search(m_Query, m_Results, m_Error);
    }

    void SubtitleSearchTask::Complete()
    {
        if (IsCancellationRequested() || !m_Completion)
            return;

        m_Completion(m_Success, std::move(m_Results), std::move(m_Error));
    }
}
