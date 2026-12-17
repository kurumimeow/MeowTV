#pragma once
#include <Windows.h>
#include <memory>

namespace MeowTV
{
    // Bridges Win32 input from the HWND thread to ImGui on the render thread.
    // Queue() is called by the Win32 thread; Process() is called by the
    // render thread immediately before starting a new ImGui frame.
    class ImGuiInputQueue final
    {
    public:
        ImGuiInputQueue();
        ~ImGuiInputQueue();

        ImGuiInputQueue(const ImGuiInputQueue&) = delete;
        ImGuiInputQueue& operator=(const ImGuiInputQueue&) = delete;

        void Queue(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
        void Process();

    private:
        class Impl;
        std::unique_ptr<Impl> m_Impl;
    };
}
