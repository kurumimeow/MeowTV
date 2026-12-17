#include "FiberPool.hpp"
#include "CancellationContext.hpp"
#include <algorithm>
#include <exception>
#include <iostream>
#include <utility>

namespace MeowTV
{
    thread_local FiberPool::Worker* FiberPool::s_CurrentWorker = nullptr;
    thread_local FiberPool::FiberTask* FiberPool::s_CurrentFiber = nullptr;

    FiberPool& FiberPool::Instance()
    {
        static FiberPool instance;
        return instance;
    }

    std::size_t FiberPool::DefaultWorkerCount()
    {
        const unsigned hardware = std::thread::hardware_concurrency();

        if (hardware == 0)
            return 32;

        /*
         * MeowTV does a lot of blocking HTTP work through
         * curl_easy_perform(), so having more workers than
         * logical CPU cores is intentional.
         */
        return std::clamp<std::size_t>(
            static_cast<std::size_t>(hardware) * 2,
            32,
            64);
    }

    void FiberPool::Initialize(std::size_t workerCount, std::size_t fibersPerWorker)
    {
        Instance().InitializeImpl(workerCount, fibersPerWorker);
    }

    void FiberPool::InitializeImpl(std::size_t workerCount, std::size_t fibersPerWorker)
    {
        if (m_Running.exchange(true))
            return;

        if (workerCount == 0)
            workerCount = DefaultWorkerCount();

        m_FibersPerWorker = std::max<std::size_t>(fibersPerWorker, 1);

        m_Workers.reserve(workerCount);

        for (std::size_t index = 0; index < workerCount; ++index)
        {
            m_Workers.emplace_back(
                [this]
                {
                    Worker worker;

                    worker.Pool = this;
                    worker.FiberLimit = m_FibersPerWorker;

                    worker.Run();
                });
        }

        std::cout
            << "FiberPool initialized with "
            << workerCount
            << " worker threads and "
            << m_FibersPerWorker
            << " fibers per worker\n";
    }

    void FiberPool::Shutdown()
    {
        Instance().ShutdownImpl();
    }

    void FiberPool::ShutdownImpl()
    {
        if (!m_Running.exchange(false))
            return;

        m_QueueCondition.notify_all();

        for (auto& worker : m_Workers)
        {
            if (worker.joinable())
                worker.join();
        }

        m_Workers.clear();

        {
            std::scoped_lock lock(m_QueueMutex);
            m_Jobs.clear();
        }
    }

    std::shared_ptr<FiberGroup> FiberPool::CreateGroup()
    {
        return std::make_shared<FiberGroup>();
    }

    void FiberPool::Push(
        Job job,
        const std::shared_ptr<FiberGroup>& group,
        const std::atomic_bool* cancellationFlag)
    {
        Instance().PushImpl(std::move(job), group, cancellationFlag);
    }

    void FiberPool::PushImpl(
        Job job,
        const std::shared_ptr<FiberGroup>& group,
        const std::atomic_bool* cancellationFlag)
    {
        if (!job)
            return;

        if (group)
            group->Add();

        {
            std::scoped_lock lock(m_QueueMutex);

            // Nested provider jobs automatically inherit the cancellation
            // flag from the fiber that submitted them. The initial task can
            // also provide a flag explicitly.
            const auto* inheritedFlag =
                cancellationFlag
                ? cancellationFlag
                : CancellationContext::CurrentFlag();

            m_Jobs.push_back({
                std::move(job),
                group,
                inheritedFlag });
        }

        m_QueueCondition.notify_one();
    }

    bool FiberPool::TryPop(QueuedJob& job)
    {
        std::scoped_lock lock(m_QueueMutex);

        if (m_Jobs.empty())
            return false;

        job = std::move(m_Jobs.front());
        m_Jobs.pop_front();

        return true;
    }

    bool FiberPool::HasPendingJobs()
    {
        std::scoped_lock lock(m_QueueMutex);
        return !m_Jobs.empty();
    }

    VOID WINAPI FiberPool::FiberTask::Entry(void* parameter)
    {
        auto* task = static_cast<FiberTask*>(parameter);

        if (!task || !task->Owner)
            return;

        FiberPool::s_CurrentFiber = task;

        try
        {
            if (task->Job.Callback)
            {
                std::invoke(task->Job.Callback);
            }
        }
        catch (const std::exception& exception)
        {
            std::cerr
                << "Fiber job exception: "
                << exception.what()
                << '\n';
        }
        catch (...)
        {
            std::cerr
                << "Unknown exception in fiber job\n";
        }

        task->Finished = true;

        if (task->Job.Group)
            task->Job.Group->CompleteOne();

        FiberPool::s_CurrentFiber = nullptr;

        SwitchToFiber(task->Owner->MainFiber);

        // The fiber is never expected to return here.
    }

    FiberPool::FiberTask::~FiberTask()
    {
        if (Handle)
        {
            DeleteFiber(Handle);
            Handle = nullptr;
        }
    }

    void FiberPool::FiberTask::Tick()
    {
        if (Finished || !Handle)
            return;

        const auto now = std::chrono::steady_clock::now();

        if (WakeTime != std::chrono::steady_clock::time_point{} && now < WakeTime)
        {
            return;
        }

        WakeTime = {};
        FiberPool::s_CurrentFiber = this;

        // Cancellation state is fiber-local, not merely thread-local. A
        // worker can run several fibers that belong to unrelated tasks, so
        // install this fiber's flag only while it is executing.
        {
            CancellationScope cancellationScope(Job.CancellationFlag);

            SwitchToFiber(Handle);
        }

        FiberPool::s_CurrentFiber = nullptr;
    }

    void FiberPool::Worker::Run()
    {
        // Every worker OS thread gets its own main fiber.
        // Jobs never execute on the ImGui/OpenGL thread.
        MainFiber = ConvertThreadToFiberEx(nullptr, FIBER_FLAG_FLOAT_SWITCH);

        if (!MainFiber)
        {
            std::cerr
                << "ConvertThreadToFiberEx failed: "
                << GetLastError()
                << '\n';

            return;
        }

        FiberPool::s_CurrentWorker = this;

        while (Pool->m_Running.load(std::memory_order_acquire) || Pool->HasPendingJobs() || !ActiveFibers.empty())
        {
            // Fill free fiber slots.
            while (ActiveFibers.size() < FiberLimit)
            {
                QueuedJob job;

                if (!Pool->TryPop(job))
                    break;

                auto task = std::make_unique<FiberTask>();

                task->Owner = this;
                task->Job = std::move(job);

                task->Handle = CreateFiberEx(
                    0,
                    0,
                    FIBER_FLAG_FLOAT_SWITCH,
                    &FiberTask::Entry,
                    task.get());

                if (!task->Handle)
                {
                    std::cerr
                        << "CreateFiberEx failed: "
                        << GetLastError()
                        << '\n';

                    if (task->Job.Group)
                        task->Job.Group->CompleteOne();

                    continue;
                }

                ActiveFibers.emplace_back(std::move(task));
            }

            bool executedSomething = false;

            for (auto& fiber : ActiveFibers)
            {
                if (fiber->Finished)
                    continue;

                const auto now = std::chrono::steady_clock::now();

                if (fiber->WakeTime !=  std::chrono::steady_clock::time_point{} &&
                    now < fiber->WakeTime)
                {
                    continue;
                }

                fiber->Tick();
                executedSomething = true;
            }

            std::erase_if(
                ActiveFibers,
                [](const auto& fiber)
                {
                    return fiber->Finished;
                });

            if (!executedSomething)
            {
                std::unique_lock lock(Pool->m_QueueMutex);

                Pool->m_QueueCondition.wait_for(lock, std::chrono::milliseconds(1));
            }
        }

        FiberPool::s_CurrentFiber = nullptr;
        FiberPool::s_CurrentWorker = nullptr;

        ConvertFiberToThread();
    }

    bool FiberPool::IsFiberThread()
    {
        return s_CurrentFiber != nullptr;
    }

    void FiberPool::YieldOnce()
    {
        if (!s_CurrentFiber || !s_CurrentWorker)
        {
            std::this_thread::yield();
            return;
        }

        s_CurrentFiber->WakeTime = {};

        SwitchToFiber(s_CurrentWorker->MainFiber);
    }

    void FiberPool::YieldFor(std::chrono::steady_clock::duration duration)
    {
        if (!s_CurrentFiber || !s_CurrentWorker)
        {
            std::this_thread::sleep_for(duration);

            return;
        }

        s_CurrentFiber->WakeTime = std::chrono::steady_clock::now() + duration;

        SwitchToFiber(s_CurrentWorker->MainFiber);
    }

    void FiberPool::Wait(const std::shared_ptr<FiberGroup>& group)
    {
        if (!group)
            return;

        /*
         * Inside a pool fiber, waiting does NOT occupy the
         * worker. We switch back to the worker's main fiber,
         * allowing it to execute another ready fiber.
         */
        if (IsFiberThread())
        {
            while (!group->IsComplete())
            {
                YieldFor(std::chrono::milliseconds(1));
            }

            return;
        }

        // Only non-fiber callers block an OS thread.
        std::unique_lock lock(group->m_Mutex);

        group->m_Condition.wait(
            lock,
            [&]
            {
                return group->IsComplete();
            });
    }
}