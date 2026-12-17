#pragma once
#include <Windows.h>
#include <atomic>

// We are not using this fallback in the current application.
namespace MeowTV::Fallback
{
    // Inactive fallback for the pre-viewport native fullscreen path.
    //
    // This preserves the fix for the old Windows-7-looking transition flash:
    // never change GWL_STYLE while entering/exiting fullscreen. Keep the normal
    // WS_OVERLAPPEDWINDOW style and remove the non-client area only through
    // WM_NCCALCSIZE while fullscreen is active.
    //
    // The current application does NOT instantiate or call this class. It is
    // kept here only so the proven native solution remains available if the
    // ImGui-platform-window fullscreen path ever needs to be replaced.
    class NativeFullscreenFallback final
    {
    public:
        bool Set(HWND window, bool enabled);
        bool IsFullscreen() const;
        void Reset();

        // If this fallback is ever wired back into Window::HandleMessage(),
        // call this before DefWindowProc and return result when it returns true.
        bool HandleWindowMessage(UINT message, LRESULT& result) const;

    private:
        struct RestoreState
        {
            WINDOWPLACEMENT Placement{ sizeof(WINDOWPLACEMENT) };
            bool WasMaximized = false;
            bool Valid = false;
        };

        bool Capture(HWND window);
        bool Enter(HWND window);
        void Exit(HWND window);

        std::atomic_bool m_Fullscreen = false;
        RestoreState m_Restore;
    };
}
