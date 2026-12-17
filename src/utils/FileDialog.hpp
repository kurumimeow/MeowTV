#pragma once
#include <atomic>
#include <mutex>
#include <optional>
#include <string>

namespace MeowTV
{
    class Window;

    class FileDialog
    {
    public:
        bool OpenSubtitle(Window& window);
        bool IsOpen() const;

        std::optional<std::string> TakeResult();

    private:
        std::atomic_bool m_Open = false;
        std::mutex m_ResultMutex;
        std::optional<std::string> m_Result;
    };
}
