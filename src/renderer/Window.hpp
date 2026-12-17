#pragma once
#include "IWindowListener.hpp"
#include <Windows.h>
#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <queue>
#include <string>
#include <string_view>

namespace MeowTV
{
    enum class WindowCursor
    {
        None,
        Arrow,
        TextInput,
        ResizeAll,
        ResizeNS,
        ResizeEW,
        ResizeNESW,
        ResizeNWSE,
        Hand,
        Wait,
        Progress,
        NotAllowed
    };

    // Owns MeowTV's single HWND and the cross-thread bridge to it. Rendering
    // never happens here; WndProc may block in Windows' move/resize loop while
    // the render thread continues independently.
    class Window final
    {
    public:
        Window() = default;
        ~Window();

        Window(const Window&) = delete;
        Window& operator=(const Window&) = delete;

        bool Create(std::string_view title, std::uint32_t width, std::uint32_t height);
        void Destroy();

        bool WaitForEvents();
        HWND Handle() const;

        // Restore (when minimized) and activate the main application window.
        // The native work is marshalled to the HWND thread.
        void BringToFront();

        void SetMouseCursor(WindowCursor cursor);
        void SetListener(IWindowListener* listener);

        // Execute native-window work on the HWND thread.
        void PostAction(std::function<void()> action);

    private:
        static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

        LRESULT HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

        void RunPendingActions();

        static HCURSOR NativeCursor(WindowCursor cursor);
        void ApplyMouseCursor();
        bool IsMouseOverClient() const;

    private:
        HWND m_Handle{};
        HINSTANCE m_Instance{};
        std::wstring m_ClassName = L"MeowTVWindow";
        IWindowListener* m_Listener{};

        std::atomic<WindowCursor> m_MouseCursor = WindowCursor::Arrow;

        std::mutex m_ActionMutex;
        std::queue<std::function<void()>> m_Actions;
    };
}
