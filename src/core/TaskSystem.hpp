#pragma once
#include "../tasks/IBackgroundTask.hpp"
#include <memory>
#include <mutex>
#include <queue>

namespace MeowTV
{
    class TaskSystem
    {
    public:
        TaskSystem();
        ~TaskSystem();

        std::shared_ptr<IBackgroundTask> Submit(std::unique_ptr<IBackgroundTask> task);

        // Called once every frame by Application on the render/application thread.
        void Update();

        void Shutdown();

    private:
        bool m_Shutdown = false;

        std::mutex m_CompletedMutex;
        std::queue<std::shared_ptr<IBackgroundTask>> m_Completed;
    };
}