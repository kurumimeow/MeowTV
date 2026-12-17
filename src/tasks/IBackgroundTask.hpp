#pragma once
#include <atomic>

namespace MeowTV
{
    class IBackgroundTask
    {
    public:
        virtual ~IBackgroundTask() = default;

        // Executed on the worker thread.
        virtual void Execute() = 0;

        // Executed on the render/application thread by TaskSystem::Update().
        virtual void Complete() = 0;

        void Cancel() noexcept
        {
            m_CancellationRequested.store(true, std::memory_order_release);
        }

        bool IsCancellationRequested() const noexcept
        {
            return m_CancellationRequested.load(std::memory_order_acquire);
        }

        const std::atomic_bool& CancellationFlag() const noexcept
        {
            return m_CancellationRequested;
        }

    private:
        std::atomic_bool m_CancellationRequested = false;
    };
}
