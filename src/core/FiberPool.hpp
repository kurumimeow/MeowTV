#pragma once
#include <Windows.h>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace MeowTV
{
    class FiberGroup
    {
        friend class FiberPool;

    public:
        bool IsComplete() const
        {
            return m_Remaining.load(std::memory_order_acquire) == 0;
        }

    private:
        void Add()
        {
            m_Remaining.fetch_add(1, std::memory_order_relaxed);
        }

        void CompleteOne()
        {
            if (m_Remaining.fetch_sub(1, std::memory_order_acq_rel) == 1)
            {
                std::scoped_lock lock(m_Mutex);
                m_Condition.notify_all();
            }
        }

    private:
        std::atomic<std::uint32_t> m_Remaining{ 0 };
        mutable std::mutex m_Mutex;
        std::condition_variable m_Condition;
    };

    class FiberPool
    {
    public:
        using Job = std::function<void()>;
        static void Initialize(std::size_t workerCount = 0, std::size_t fibersPerWorker = 4);
        static void Shutdown();
        static void Push(
            Job job,
            const std::shared_ptr<FiberGroup>& group = {},
            const std::atomic_bool* cancellationFlag = nullptr);
        static std::shared_ptr<FiberGroup> CreateGroup();
        static void Wait(const std::shared_ptr<FiberGroup>& group);
        static void YieldOnce();
        static void YieldFor(std::chrono::steady_clock::duration duration);
        static bool IsFiberThread();

    private:
        struct QueuedJob
        {
            Job Callback;
            std::shared_ptr<FiberGroup> Group;
            const std::atomic_bool* CancellationFlag = nullptr;
        };

        struct Worker;

        struct FiberTask
        {
            Worker* Owner = nullptr;
            QueuedJob Job;
            LPVOID Handle = nullptr;
            bool Finished = false;
            std::chrono::steady_clock::time_point WakeTime{};

            static VOID WINAPI Entry(void* parameter);
            void Tick();

            ~FiberTask();
        };

        struct Worker
        {
            FiberPool* Pool = nullptr;
            LPVOID MainFiber = nullptr;
            std::size_t FiberLimit = 4;
            std::vector<std::unique_ptr<FiberTask>> ActiveFibers;

            void Run();
        };

    private:
        FiberPool() = default;
        ~FiberPool() = default;

        FiberPool(const FiberPool&) = delete;
        FiberPool(FiberPool&&) = delete;
        FiberPool& operator=(const FiberPool&) = delete;
        FiberPool& operator=(FiberPool&&) = delete;

        static FiberPool& Instance();
        void InitializeImpl(std::size_t workerCount, std::size_t fibersPerWorker);
        void ShutdownImpl();
        void PushImpl(
            Job job,
            const std::shared_ptr<FiberGroup>& group,
            const std::atomic_bool* cancellationFlag);
        bool TryPop(QueuedJob& job);
        bool HasPendingJobs();
        static std::size_t DefaultWorkerCount();

    private:
        std::atomic_bool m_Running{ false };
        std::mutex m_QueueMutex;
        std::condition_variable m_QueueCondition;
        std::deque<QueuedJob> m_Jobs;
        std::vector<std::thread> m_Workers;
        std::size_t m_FibersPerWorker = 4;
        static thread_local Worker* s_CurrentWorker;
        static thread_local FiberTask* s_CurrentFiber;
    };
}