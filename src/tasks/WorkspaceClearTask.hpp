#pragma once
#include "IBackgroundTask.hpp"
#include "../workspace/Workspace.hpp"
#include <memory>

namespace MeowTV
{
    class WorkspaceClearTask final : public IBackgroundTask
    {
    public:
        explicit WorkspaceClearTask(Workspace::RetiredData data);

        void Execute() override;
        void Complete() override;

    private:
        std::unique_ptr<Workspace::RetiredData> m_Data;
    };
}
