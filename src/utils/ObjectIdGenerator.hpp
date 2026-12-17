#pragma once
#include "../core/Types.hpp"
#include <atomic>

namespace MeowTV
{
    class ObjectIdGenerator
    {
    public:
        ObjectId Next()
        {
            return m_Next.fetch_add(1, std::memory_order_relaxed);
        }

        void Reset()
        {
            m_Next.store(1, std::memory_order_relaxed);
        }

    private:
        std::atomic<ObjectId> m_Next{ 1 };
    };
}