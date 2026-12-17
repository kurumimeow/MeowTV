#include "WorkspaceClearTask.hpp"
#include <utility>

namespace MeowTV
{
    WorkspaceClearTask::WorkspaceClearTask(Workspace::RetiredData data) :
        m_Data(std::make_unique<Workspace::RetiredData>(std::move(data)))
    {
    }

    void WorkspaceClearTask::Execute()
    {
        m_Data.reset();
    }

    void WorkspaceClearTask::Complete()
    {
    }
}
