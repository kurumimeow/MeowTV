#pragma once
#include <atomic>

namespace MeowTV
{
    class CancellationContext
    {
    public:
        static const std::atomic_bool* CurrentFlag() noexcept
        {
            return s_CurrentFlag;
        }

        static bool IsCancellationRequested() noexcept
        {
            return s_CurrentFlag && s_CurrentFlag->load(std::memory_order_acquire);
        }

    private:
        friend class CancellationScope;

        inline static thread_local const std::atomic_bool* s_CurrentFlag = nullptr;
    };

    class CancellationScope
    {
    public:
        explicit CancellationScope(const std::atomic_bool* flag) noexcept :
            m_PreviousFlag(CancellationContext::s_CurrentFlag)
        {
            CancellationContext::s_CurrentFlag = flag;
        }

        ~CancellationScope()
        {
            CancellationContext::s_CurrentFlag = m_PreviousFlag;
        }

        CancellationScope(const CancellationScope&) = delete;
        CancellationScope& operator=(const CancellationScope&) = delete;

    private:
        const std::atomic_bool* m_PreviousFlag = nullptr;
    };
}
