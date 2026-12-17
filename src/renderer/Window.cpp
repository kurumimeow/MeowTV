#include "Window.hpp"
#include "../resources/Resource.hpp"
#include <dwmapi.h>
#include <utility>

#pragma comment(lib, "dwmapi.lib")

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_CAPTION_COLOR
#define DWMWA_CAPTION_COLOR 35
#endif
#ifndef DWMWA_TEXT_COLOR
#define DWMWA_TEXT_COLOR 36
#endif
#ifndef DWMWA_BORDER_COLOR
#define DWMWA_BORDER_COLOR 34
#endif

namespace MeowTV
{
    namespace
    {
        constexpr UINT WindowCursorMessage = WM_APP + 1;
        constexpr UINT WindowActionMessage = WM_APP + 2;
    }

    Window::~Window()
    {
        Destroy();
    }

    bool Window::Create(
        std::string_view title,
        std::uint32_t width,
        std::uint32_t height)
    {
        Destroy();
        m_Instance = GetModuleHandleW(nullptr);

        // Load both icon sizes from the executable's embedded transparent icon
        // resource. LR_SHARED keeps the resource-owned handles valid for the
        // lifetime of the process; they must not be destroyed by Window.
        const HICON largeIcon = static_cast<HICON>(LoadImageW(
            m_Instance,
            MAKEINTRESOURCEW(IDI_MEOWTV),
            IMAGE_ICON,
            GetSystemMetrics(SM_CXICON),
            GetSystemMetrics(SM_CYICON),
            LR_DEFAULTCOLOR | LR_SHARED));
        const HICON smallIcon = static_cast<HICON>(LoadImageW(
            m_Instance,
            MAKEINTRESOURCEW(IDI_MEOWTV),
            IMAGE_ICON,
            GetSystemMetrics(SM_CXSMICON),
            GetSystemMetrics(SM_CYSMICON),
            LR_DEFAULTCOLOR | LR_SHARED));

        WNDCLASSEXW windowClass{};
        windowClass.cbSize = sizeof(windowClass);
        windowClass.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
        windowClass.lpfnWndProc = WndProc;
        windowClass.hInstance = m_Instance;
        windowClass.hIcon = largeIcon;
        windowClass.hIconSm = smallIcon;
        windowClass.hCursor = LoadCursor(nullptr, IDC_ARROW);
        windowClass.hbrBackground =
            reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
        windowClass.lpszClassName = m_ClassName.c_str();

        if (!RegisterClassExW(&windowClass) &&
            GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        {
            m_Instance = nullptr;
            return false;
        }

        std::wstring windowTitle(title.begin(), title.end());
        constexpr DWORD style = WS_OVERLAPPEDWINDOW;
        constexpr DWORD exStyle = 0;

        RECT rectangle
        {
            0,
            0,
            static_cast<LONG>(width),
            static_cast<LONG>(height)
        };

        if (!AdjustWindowRectEx(&rectangle, style, FALSE, exStyle))
        {
            UnregisterClassW(m_ClassName.c_str(), m_Instance);
            m_Instance = nullptr;
            return false;
        }

        m_Handle = CreateWindowExW(
            exStyle,
            m_ClassName.c_str(),
            windowTitle.c_str(),
            style,
            CW_USEDEFAULT,
            CW_USEDEFAULT,
            rectangle.right - rectangle.left,
            rectangle.bottom - rectangle.top,
            nullptr,
            nullptr,
            m_Instance,
            this);

        if (!m_Handle)
        {
            UnregisterClassW(m_ClassName.c_str(), m_Instance);
            m_Instance = nullptr;
            return false;
        }

        // Explicitly set the per-window icons too, so the title bar, Alt+Tab,
        // and taskbar use the same artwork as the registered window class.
        if (largeIcon)
        {
            SendMessageW(
                m_Handle,
                WM_SETICON,
                ICON_BIG,
                reinterpret_cast<LPARAM>(largeIcon));
        }
        if (smallIcon)
        {
            SendMessageW(
                m_Handle,
                WM_SETICON,
                ICON_SMALL,
                reinterpret_cast<LPARAM>(smallIcon));
        }

        // Match the native title bar to MeowTV's dark UI. Newer Windows builds
        // use attribute 20; older Windows 10 builds used attribute 19.
        const BOOL useDarkMode = TRUE;
        if (FAILED(DwmSetWindowAttribute(
            m_Handle,
            DWMWA_USE_IMMERSIVE_DARK_MODE,
            &useDarkMode,
            sizeof(useDarkMode))))
        {
            constexpr DWORD LegacyImmersiveDarkModeAttribute = 19;
            DwmSetWindowAttribute(
                m_Handle,
                LegacyImmersiveDarkModeAttribute,
                &useDarkMode,
                sizeof(useDarkMode));
        }

        // Windows 11 also allows an exact caption color. These calls are
        // harmless on versions that do not support the attributes.
        const COLORREF captionColor = RGB(9, 13, 19);
        const COLORREF captionTextColor = RGB(235, 238, 244);
        const COLORREF captionBorderColor = RGB(9, 13, 19);
        DwmSetWindowAttribute(
            m_Handle,
            DWMWA_CAPTION_COLOR,
            &captionColor,
            sizeof(captionColor));
        DwmSetWindowAttribute(
            m_Handle,
            DWMWA_TEXT_COLOR,
            &captionTextColor,
            sizeof(captionTextColor));
        DwmSetWindowAttribute(
            m_Handle,
            DWMWA_BORDER_COLOR,
            &captionBorderColor,
            sizeof(captionBorderColor));

        ShowWindow(m_Handle, SW_SHOWDEFAULT);
        UpdateWindow(m_Handle);
        return true;
    }

    void Window::Destroy()
    {
        if (m_Handle)
        {
            DestroyWindow(m_Handle);
            m_Handle = nullptr;
        }

        {
            std::scoped_lock lock(m_ActionMutex);
            std::queue<std::function<void()>> empty;
            m_Actions.swap(empty);
        }

        if (m_Instance)
        {
            UnregisterClassW(m_ClassName.c_str(), m_Instance);
            m_Instance = nullptr;
        }
    }

    bool Window::WaitForEvents()
    {
        MSG message{};
        const BOOL status = GetMessageW(&message, nullptr, 0, 0);

        if (status <= 0)
            return false;

        TranslateMessage(&message);
        DispatchMessageW(&message);

        // DefWindowProc can remain inside Windows' native move/resize modal
        // loop. Only this HWND thread is blocked; OpenGL/mpv keeps rendering.
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
        {
            if (message.message == WM_QUIT)
                return false;

            TranslateMessage(&message);
            DispatchMessageW(&message);
        }

        return true;
    }

    HWND Window::Handle() const
    {
        return m_Handle;
    }

    void Window::BringToFront()
    {
        PostAction([this]
        {
            if (!m_Handle)
                return;

            if (IsIconic(m_Handle))
                ShowWindow(m_Handle, SW_RESTORE);
            else if (!IsWindowVisible(m_Handle))
                ShowWindow(m_Handle, SW_SHOW);

            // This is called in response to interaction with one of our own
            // presentation windows, so Windows allows the process to return
            // activation to its main HWND without making it topmost.
            BringWindowToTop(m_Handle);
            SetForegroundWindow(m_Handle);
            SetActiveWindow(m_Handle);
        });
    }

    void Window::SetMouseCursor(WindowCursor cursor)
    {
        const WindowCursor previous =
            m_MouseCursor.exchange(cursor, std::memory_order_acq_rel);

        if (previous != cursor && m_Handle)
            PostMessageW(m_Handle, WindowCursorMessage, 0, 0);
    }

    void Window::SetListener(IWindowListener* listener)
    {
        m_Listener = listener;
    }

    void Window::PostAction(std::function<void()> action)
    {
        if (!m_Handle || !action)
            return;

        {
            std::scoped_lock lock(m_ActionMutex);
            m_Actions.push(std::move(action));
        }

        PostMessageW(m_Handle, WindowActionMessage, 0, 0);
    }

    void Window::RunPendingActions()
    {
        while (true)
        {
            std::function<void()> action;

            {
                std::scoped_lock lock(m_ActionMutex);
                if (m_Actions.empty())
                    break;

                action = std::move(m_Actions.front());
                m_Actions.pop();
            }

            if (action)
                action();
        }
    }

    HCURSOR Window::NativeCursor(WindowCursor cursor)
    {
        switch (cursor)
        {
        case WindowCursor::None:       return nullptr;
        case WindowCursor::TextInput:  return LoadCursor(nullptr, IDC_IBEAM);
        case WindowCursor::ResizeAll:  return LoadCursor(nullptr, IDC_SIZEALL);
        case WindowCursor::ResizeNS:   return LoadCursor(nullptr, IDC_SIZENS);
        case WindowCursor::ResizeEW:   return LoadCursor(nullptr, IDC_SIZEWE);
        case WindowCursor::ResizeNESW: return LoadCursor(nullptr, IDC_SIZENESW);
        case WindowCursor::ResizeNWSE: return LoadCursor(nullptr, IDC_SIZENWSE);
        case WindowCursor::Hand:       return LoadCursor(nullptr, IDC_HAND);
        case WindowCursor::Wait:       return LoadCursor(nullptr, IDC_WAIT);
        case WindowCursor::Progress:   return LoadCursor(nullptr, IDC_APPSTARTING);
        case WindowCursor::NotAllowed: return LoadCursor(nullptr, IDC_NO);
        case WindowCursor::Arrow:
        default:                       return LoadCursor(nullptr, IDC_ARROW);
        }
    }

    void Window::ApplyMouseCursor()
    {
        SetCursor(NativeCursor(
            m_MouseCursor.load(std::memory_order_acquire)));
    }

    bool Window::IsMouseOverClient() const
    {
        if (!m_Handle)
            return false;

        POINT point{};
        if (!GetCursorPos(&point) || WindowFromPoint(point) != m_Handle)
            return false;

        POINT clientPoint = point;
        RECT clientRect{};

        return ScreenToClient(m_Handle, &clientPoint) &&
            GetClientRect(m_Handle, &clientRect) &&
            PtInRect(&clientRect, clientPoint) != FALSE;
    }

    LRESULT CALLBACK Window::WndProc(
        HWND hwnd,
        UINT msg,
        WPARAM wParam,
        LPARAM lParam)
    {
        Window* window = reinterpret_cast<Window*>(
            GetWindowLongPtrW(hwnd, GWLP_USERDATA));

        if (!window && msg == WM_NCCREATE)
        {
            const auto* create =
                reinterpret_cast<const CREATESTRUCTW*>(lParam);
            window = static_cast<Window*>(create->lpCreateParams);

            if (window)
            {
                window->m_Handle = hwnd;
                SetWindowLongPtrW(
                    hwnd,
                    GWLP_USERDATA,
                    reinterpret_cast<LONG_PTR>(window));
            }
        }

        return window
            ? window->HandleMessage(msg, wParam, lParam)
            : DefWindowProcW(hwnd, msg, wParam, lParam);
    }

    LRESULT Window::HandleMessage(
        UINT msg,
        WPARAM wParam,
        LPARAM lParam)
    {
        if (msg == WM_SETCURSOR && LOWORD(lParam) == HTCLIENT)
        {
            ApplyMouseCursor();
            return TRUE;
        }

        if (m_Listener)
        {
            LRESULT result{};
            if (m_Listener->OnWindowMessage(
                    m_Handle,
                    msg,
                    wParam,
                    lParam,
                    result))
            {
                return result;
            }
        }

        switch (msg)
        {
        case WindowCursorMessage:
            if (IsMouseOverClient())
                ApplyMouseCursor();
            return 0;

        case WindowActionMessage:
            RunPendingActions();
            return 0;

        case WM_ERASEBKGND:
            // OpenGL owns the client surface; never let GDI flash a default
            // white background during style/size transitions.
            return TRUE;

        case WM_CLOSE:
            // Renderer::Shutdown destroys the HWND after the render thread has
            // stopped, so the OpenGL context never outlives its window/DC.
            PostQuitMessage(0);
            return 0;

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;

        case WM_NCDESTROY:
            SetWindowLongPtrW(m_Handle, GWLP_USERDATA, 0);
            break;
        }

        return DefWindowProcW(m_Handle, msg, wParam, lParam);
    }
}
