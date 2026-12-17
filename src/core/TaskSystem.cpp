#include "TaskSystem.hpp"
#include "FiberPool.hpp"
#include <utility>

namespace MeowTV
{
    TaskSystem::TaskSystem()
    {
        FiberPool::Initialize();
    }

    TaskSystem::~TaskSystem()
    {
        Shutdown();
    }

    std::shared_ptr<IBackgroundTask> TaskSystem::Submit(std::unique_ptr<IBackgroundTask> task)
    {
        if (!task || m_Shutdown)
            return {};

        // std::function needs a copyable callable, so keep the task alive
        // with shared_ptr until Execute() has finished and Complete() runs.
        auto sharedTask = std::shared_ptr<IBackgroundTask>(std::move(task));

        FiberPool::Push(
            [this, sharedTask]
            {
                sharedTask->Execute();

                std::scoped_lock lock(m_CompletedMutex);
                m_Completed.emplace(sharedTask);
            },
            {},
            &sharedTask->CancellationFlag());

        return sharedTask;
    }

    void TaskSystem::Update()
    {
        while (true)
        {
            std::shared_ptr<IBackgroundTask> task;

            {
                std::scoped_lock lock(m_CompletedMutex);

                if (m_Completed.empty())
                    break;

                task = std::move(m_Completed.front());
                m_Completed.pop();
            }

            // Complete() always executes on the render/application thread.
            task->Complete();
        }
    }

    void TaskSystem::Shutdown()
    {
        if (m_Shutdown)
            return;

        m_Shutdown = true;

        // Wait for all FiberPool jobs before objects used by those jobs
        // (providers, Curl global state, etc.) are destroyed.
        FiberPool::Shutdown();

        std::scoped_lock lock(m_CompletedMutex);

        while (!m_Completed.empty())
        {
            m_Completed.pop();
        }
    }
}
