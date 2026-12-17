#include "ImGuiInputQueue.hpp"
#include <cfloat>
#include <imgui.h>
#include <mutex>
#include <utility>
#include <vector>
#include <windowsx.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

namespace MeowTV
{
    class ImGuiInputQueue::Impl final
    {
    public:
        void Queue(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
        {
            switch (message)
            {
            case WM_MOUSEMOVE:
            {
                TrackMouseLeave(window);

                // WM_MOUSEMOVE supplies client-relative coordinates. Dear
                // ImGui's Win32 backend converts them to absolute desktop
                // coordinates when multi-viewports are enabled because every
                // ImGui viewport shares the OS desktop coordinate space.
                //
                // Keep both representations here: Queue() runs on the HWND
                // thread where ClientToScreen() observes the coordinates at
                // the exact time the message was delivered, while Process()
                // decides which representation ImGui currently expects.
                POINT clientPoint {
                    GET_X_LPARAM(lParam),
                    GET_Y_LPARAM(lParam)
                };
                POINT screenPoint = clientPoint;
                ClientToScreen(window, &screenPoint);

                Push(
                    {
                        .Type = EventType::MousePosition,
                        .X = static_cast<float>(clientPoint.x),
                        .Y = static_cast<float>(clientPoint.y),
                        .ScreenX = static_cast<float>(screenPoint.x),
                        .ScreenY = static_cast<float>(screenPoint.y)
                    });
                break;
            }

            case WM_MOUSELEAVE:
                m_MouseTracked = false;
                Push({ .Type = EventType::MouseLeave });
                break;

            case WM_LBUTTONDOWN:
            case WM_LBUTTONDBLCLK:
            case WM_RBUTTONDOWN:
            case WM_RBUTTONDBLCLK:
            case WM_MBUTTONDOWN:
            case WM_MBUTTONDBLCLK:
            case WM_XBUTTONDOWN:
            case WM_XBUTTONDBLCLK:
                QueueMouseButton(window, message, wParam, true);
                break;

            case WM_LBUTTONUP:
            case WM_RBUTTONUP:
            case WM_MBUTTONUP:
            case WM_XBUTTONUP:
                QueueMouseButton(window, message, wParam, false);
                break;

            case WM_MOUSEWHEEL:
                Push(
                    {
                        .Type = EventType::MouseWheel,
                        .Y = static_cast<float>(GET_WHEEL_DELTA_WPARAM(wParam)) /
                            static_cast<float>(WHEEL_DELTA)
                    });
                break;

            case WM_MOUSEHWHEEL:
                Push(
                    {
                        .Type = EventType::MouseWheel,
                        .X = -static_cast<float>(GET_WHEEL_DELTA_WPARAM(wParam)) /
                            static_cast<float>(WHEEL_DELTA)
                    });
                break;

            case WM_CAPTURECHANGED:
                QueueCaptureLost(window, lParam);
                break;

            case WM_KEYDOWN:
            case WM_KEYUP:
            case WM_SYSKEYDOWN:
            case WM_SYSKEYUP:
            case WM_CHAR:
            case WM_SETFOCUS:
                Push(
                    {
                        .Type = EventType::Win32Message,
                        .Window = window,
                        .Message = message,
                        .WParam = wParam,
                        .LParam = lParam
                    });
                break;

            case WM_KILLFOCUS:
            {
                // Dear ImGui's official multi-viewport example owns every HWND
                // on one thread, so a focus transfer from the main viewport to
                // another ImGui viewport is processed in-order as KILLFOCUS then
                // SETFOCUS. MeowTV's main HWND is intentionally on a different
                // thread; replaying its deferred KILLFOCUS after the secondary
                // viewport already received SETFOCUS makes ImGui think the whole
                // application lost focus and consumes the first click.
                //
                // RendererCreateWindow marks every Dear ImGui platform HWND
                // with this Win32 property. Suppress only transfers to those
                // windows; native dialogs or unrelated same-process HWNDs keep
                // their ordinary focus-loss event.
                const HWND nextFocus = reinterpret_cast<HWND>(wParam);

                if (nextFocus && GetPropW(nextFocus, L"MeowTV.ImGuiPlatformViewport") != nullptr)
                {
                    break;
                }

                Push(
                    {
                        .Type = EventType::Win32Message,
                        .Window = window,
                        .Message = message,
                        .WParam = wParam,
                        .LParam = lParam
                    });
                break;
            }
            }
        }

        void Process()
        {
            std::vector<Event> events;

            {
                const std::lock_guard lock(m_Mutex);
                events.swap(m_Events);
            }

            ImGuiIO& io = ImGui::GetIO();

            for (const auto& event : events)
            {
                switch (event.Type)
                {
                case EventType::MousePosition:
                    if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
                    {
                        io.AddMousePosEvent(event.ScreenX, event.ScreenY);
                    }
                    else
                    {
                        io.AddMousePosEvent(event.X, event.Y);
                    }
                    break;

                case EventType::MouseLeave:
                    io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
                    break;

                case EventType::MouseButton:
                    io.AddMouseButtonEvent(event.Button, event.Down);
                    break;

                case EventType::MouseWheel:
                    io.AddMouseWheelEvent(event.X, event.Y);
                    break;

                case EventType::Win32Message:
                    ImGui_ImplWin32_WndProcHandler(event.Window, event.Message, event.WParam, event.LParam);
                    break;
                }
            }
        }

    private:
        enum class EventType
        {
            MousePosition,
            MouseLeave,
            MouseButton,
            MouseWheel,
            Win32Message
        };

        struct Event
        {
            EventType Type{};
            float X = 0.0f;
            float Y = 0.0f;
            float ScreenX = 0.0f;
            float ScreenY = 0.0f;
            int Button = 0;
            bool Down = false;
            HWND Window{};
            UINT Message{};
            WPARAM WParam{};
            LPARAM LParam{};
        };

        static int MouseButton(UINT message, WPARAM wParam)
        {
            switch (message)
            {
            case WM_RBUTTONDOWN:
            case WM_RBUTTONDBLCLK:
            case WM_RBUTTONUP:
                return 1;

            case WM_MBUTTONDOWN:
            case WM_MBUTTONDBLCLK:
            case WM_MBUTTONUP:
                return 2;

            case WM_XBUTTONDOWN:
            case WM_XBUTTONDBLCLK:
            case WM_XBUTTONUP:
                return GET_XBUTTON_WPARAM(wParam) == XBUTTON1 ? 3 : 4;

            default:
                return 0;
            }
        }

        void TrackMouseLeave(HWND window)
        {
            if (m_MouseTracked)
                return;

            TRACKMOUSEEVENT track{};
            track.cbSize = sizeof(track);
            track.dwFlags = TME_LEAVE;
            track.hwndTrack = window;

            TrackMouseEvent(&track);
            m_MouseTracked = true;
        }

        void QueueMouseButton(HWND window, UINT message, WPARAM wParam, bool down)
        {
            const int button = MouseButton(message, wParam);
            const unsigned int mask = 1u << button;

            if (down)
            {
                if (m_MouseButtonsDown == 0 && GetCapture() == nullptr)
                    SetCapture(window);

                m_MouseButtonsDown |= mask;
            }
            else
            {
                m_MouseButtonsDown &= ~mask;

                if (m_MouseButtonsDown == 0 && GetCapture() == window)
                    ReleaseCapture();
            }

            Push(
                {
                    .Type = EventType::MouseButton,
                    .Button = button,
                    .Down = down
                });
        }

        void QueueCaptureLost(HWND window, LPARAM lParam)
        {
            if (reinterpret_cast<HWND>(lParam) == window || m_MouseButtonsDown == 0)
            {
                return;
            }

            for (int button = 0; button < 5; ++button)
            {
                if ((m_MouseButtonsDown & (1u << button)) == 0)
                    continue;

                Push(
                    {
                        .Type = EventType::MouseButton,
                        .Button = button,
                        .Down = false
                    });
            }

            m_MouseButtonsDown = 0;
        }

        void Push(Event event)
        {
            const std::lock_guard lock(m_Mutex);

            // Intermediate mouse positions can be dropped safely until another
            // input event establishes an ordering boundary.
            if (event.Type == EventType::MousePosition &&
                !m_Events.empty() &&
                m_Events.back().Type == EventType::MousePosition)
            {
                m_Events.back() = event;
                return;
            }

            m_Events.emplace_back(std::move(event));
        }

    private:
        std::mutex m_Mutex;
        std::vector<Event> m_Events;
        unsigned int m_MouseButtonsDown = 0;
        bool m_MouseTracked = false;
    };

    ImGuiInputQueue::ImGuiInputQueue() :
        m_Impl(std::make_unique<Impl>())
    {
    }

    ImGuiInputQueue::~ImGuiInputQueue() = default;

    void ImGuiInputQueue::Queue(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        m_Impl->Queue(window, message, wParam, lParam);
    }

    void ImGuiInputQueue::Process()
    {
        m_Impl->Process();
    }
}
