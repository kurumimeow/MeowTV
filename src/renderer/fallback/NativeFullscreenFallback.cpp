#include "NativeFullscreenFallback.hpp"

namespace MeowTV::Fallback
{
    bool NativeFullscreenFallback::Set(HWND window, bool enabled)
    {
        if (!window)
            return false;

        if (IsFullscreen() == enabled)
            return true;

        if (enabled)
            return Enter(window);

        Exit(window);
        return true;
    }

    bool NativeFullscreenFallback::IsFullscreen() const
    {
        return m_Fullscreen.load(std::memory_order_acquire);
    }

    void NativeFullscreenFallback::Reset()
    {
        m_Fullscreen.store(false, std::memory_order_release);
        m_Restore = {};
        m_Restore.Placement.length = sizeof(WINDOWPLACEMENT);
    }

    bool NativeFullscreenFallback::HandleWindowMessage(
        UINT message,
        LRESULT& result) const
    {
        if (!IsFullscreen())
            return false;

        if (message == WM_NCCALCSIZE)
        {
            // The HWND retains WS_OVERLAPPEDWINDOW, but fullscreen has no
            // non-client area. This is the key part of the flash-free fix.
            result = 0;
            return true;
        }

        if (message == WM_NCHITTEST)
        {
            result = HTCLIENT;
            return true;
        }

        return false;
    }

    bool NativeFullscreenFallback::Capture(HWND window)
    {
        RestoreState state{};
        state.Placement.length = sizeof(WINDOWPLACEMENT);

        if (!GetWindowPlacement(window, &state.Placement))
            return false;

        state.WasMaximized =
            IsZoomed(window) != FALSE ||
            state.Placement.showCmd == SW_SHOWMAXIMIZED;
        state.Valid = true;

        m_Restore = state;
        return true;
    }

    bool NativeFullscreenFallback::Enter(HWND window)
    {
        if (!Capture(window))
            return false;

        MONITORINFO monitorInfo{};
        monitorInfo.cbSize = sizeof(monitorInfo);

        const HMONITOR monitor = MonitorFromWindow(
            window,
            MONITOR_DEFAULTTONEAREST);

        if (!monitor || !GetMonitorInfoW(monitor, &monitorInfo))
        {
            Reset();
            return false;
        }

        // Publish fullscreen before SetWindowPlacement/SetWindowPos so all
        // synchronous WM_NCCALCSIZE messages already see the fullscreen state.
        // Do NOT call SetWindowLongPtr(GWL_STYLE): that style mutation was the
        // operation that made DWM compose the old-sized legacy-looking frame.
        m_Fullscreen.store(true, std::memory_order_release);

        if (m_Restore.WasMaximized || IsZoomed(window))
        {
            WINDOWPLACEMENT placement{};
            placement.length = sizeof(WINDOWPLACEMENT);

            if (GetWindowPlacement(window, &placement))
            {
                placement.showCmd = SW_SHOWNORMAL;
                SetWindowPlacement(window, &placement);
            }
        }

        const RECT& bounds = monitorInfo.rcMonitor;

        if (SetWindowPos(
                window,
                HWND_TOP,
                bounds.left,
                bounds.top,
                bounds.right - bounds.left,
                bounds.bottom - bounds.top,
                SWP_FRAMECHANGED | SWP_NOOWNERZORDER | SWP_NOACTIVATE))
        {
            return true;
        }

        Exit(window);
        return false;
    }

    void NativeFullscreenFallback::Exit(HWND window)
    {
        if (!m_Restore.Valid)
        {
            m_Fullscreen.store(false, std::memory_order_release);
            return;
        }

        const RestoreState restore = m_Restore;

        // Return WM_NCCALCSIZE to normal handling before restoring placement.
        m_Fullscreen.store(false, std::memory_order_release);

        if (restore.WasMaximized)
        {
            WINDOWPLACEMENT placement{};
            placement.length = sizeof(WINDOWPLACEMENT);

            if (GetWindowPlacement(window, &placement))
            {
                placement.showCmd = SW_SHOWMAXIMIZED;
                SetWindowPlacement(window, &placement);

                placement.flags = restore.Placement.flags;
                placement.ptMinPosition = restore.Placement.ptMinPosition;
                placement.ptMaxPosition = restore.Placement.ptMaxPosition;
                placement.rcNormalPosition = restore.Placement.rcNormalPosition;
                placement.showCmd = SW_SHOWMAXIMIZED;
                SetWindowPlacement(window, &placement);
            }
        }
        else
        {
            WINDOWPLACEMENT placement = restore.Placement;
            placement.length = sizeof(WINDOWPLACEMENT);
            placement.showCmd = SW_SHOWNORMAL;
            SetWindowPlacement(window, &placement);
        }

        SetWindowPos(
            window,
            HWND_NOTOPMOST,
            0,
            0,
            0,
            0,
            SWP_FRAMECHANGED |
                SWP_NOMOVE |
                SWP_NOSIZE |
                SWP_NOOWNERZORDER |
                SWP_NOACTIVATE);

        m_Restore = {};
        m_Restore.Placement.length = sizeof(WINDOWPLACEMENT);
    }
}
