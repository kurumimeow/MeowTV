#include "ImGuiViewportBackend.hpp"
#include "GraphicsDevice.hpp"
#include <Windows.h>
#include <imgui.h>

namespace
{
    struct ViewportRendererData
    {
        MeowTV::GraphicsDevice::ViewportSurface Surface;
    };

    MeowTV::GraphicsDevice* g_GraphicsDevice = nullptr;
    constexpr wchar_t ImGuiViewportProperty[] = L"MeowTV.ImGuiPlatformViewport";

    void PrepareCompositedFullscreen(ImGuiViewport* viewport, HWND hwnd)
    {
        if (!viewport || !hwnd)
            return;

        // PiP remains TopMost. A borderless secondary viewport without TopMost
        // is MeowTV's fullscreen presentation. Convert its monitor-sized popup
        // into a normal composited application window before OpenGL sees it.
        const ImGuiViewportFlags presentationFlags = ImGuiViewportFlags_NoDecoration | ImGuiViewportFlags_NoTaskBarIcon;

        if ((viewport->Flags & presentationFlags) != presentationFlags ||
            (viewport->Flags & ImGuiViewportFlags_TopMost) != 0)
        {
            return;
        }

        LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
        style &= ~static_cast<LONG_PTR>(WS_POPUP);
        style |= WS_CLIPCHILDREN | WS_CLIPSIBLINGS;
        SetWindowLongPtrW(hwnd, GWL_STYLE, style);

        LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
        exStyle &= ~static_cast<LONG_PTR>(WS_EX_TOOLWINDOW | WS_EX_TOPMOST);
        exStyle |= WS_EX_APPWINDOW;
        SetWindowLongPtrW(hwnd, GWL_EXSTYLE, exStyle);

        SetWindowPos(
            hwnd,
            HWND_NOTOPMOST,
            0, 0, 0, 0,
            SWP_NOMOVE |
                SWP_NOSIZE |
                SWP_NOACTIVATE |
                SWP_NOOWNERZORDER |
                SWP_FRAMECHANGED);
    }

    void RendererCreateWindow(ImGuiViewport* viewport)
    {
        IM_ASSERT(viewport != nullptr);
        IM_ASSERT(viewport->RendererUserData == nullptr);
        IM_ASSERT(g_GraphicsDevice != nullptr);

        if (!viewport || viewport->RendererUserData || !g_GraphicsDevice)
            return;

        auto* data = IM_NEW(ViewportRendererData)();

        const HWND hwnd = static_cast<HWND>(viewport->PlatformHandle);
        PrepareCompositedFullscreen(viewport, hwnd);

        if (!g_GraphicsDevice->CreateViewportSurface(hwnd, data->Surface))
        {
            IM_DELETE(data);
            return;
        }

        viewport->RendererUserData = data;

        if (viewport->PlatformHandle)
        {
            SetPropW(static_cast<HWND>(viewport->PlatformHandle), ImGuiViewportProperty, reinterpret_cast<HANDLE>(1));
        }
    }

    void RendererDestroyWindow(ImGuiViewport* viewport)
    {
        if (!viewport || !viewport->RendererUserData)
            return;

        auto* data = static_cast<ViewportRendererData*>(viewport->RendererUserData);

        if (viewport->PlatformHandle)
        {
            RemovePropW(static_cast<HWND>(viewport->PlatformHandle), ImGuiViewportProperty);
        }

        if (g_GraphicsDevice)
            g_GraphicsDevice->DestroyViewportSurface(data->Surface);

        IM_DELETE(data);
        viewport->RendererUserData = nullptr;
    }

    void PlatformRenderWindow(ImGuiViewport* viewport, void*)
    {
        if (!viewport || !viewport->RendererUserData || !g_GraphicsDevice)
            return;

        const auto* data = static_cast<const ViewportRendererData*>(viewport->RendererUserData);

        g_GraphicsDevice->MakeCurrent(data->Surface);
    }

    void RendererSwapBuffers(ImGuiViewport* viewport, void*)
    {
        if (!viewport || !viewport->RendererUserData || !g_GraphicsDevice)
            return;

        const auto* data = static_cast<const ViewportRendererData*>(viewport->RendererUserData);

        g_GraphicsDevice->Present(data->Surface);
    }

    HCURSOR NativeImGuiCursor(ImGuiMouseCursor cursor)
    {
        switch (cursor)
        {
        case ImGuiMouseCursor_None:       return nullptr;
        case ImGuiMouseCursor_TextInput:  return LoadCursor(nullptr, IDC_IBEAM);
        case ImGuiMouseCursor_ResizeAll:  return LoadCursor(nullptr, IDC_SIZEALL);
        case ImGuiMouseCursor_ResizeNS:   return LoadCursor(nullptr, IDC_SIZENS);
        case ImGuiMouseCursor_ResizeEW:   return LoadCursor(nullptr, IDC_SIZEWE);
        case ImGuiMouseCursor_ResizeNESW: return LoadCursor(nullptr, IDC_SIZENESW);
        case ImGuiMouseCursor_ResizeNWSE: return LoadCursor(nullptr, IDC_SIZENWSE);
        case ImGuiMouseCursor_Hand:       return LoadCursor(nullptr, IDC_HAND);
        case ImGuiMouseCursor_Wait:       return LoadCursor(nullptr, IDC_WAIT);
        case ImGuiMouseCursor_Progress:   return LoadCursor(nullptr, IDC_APPSTARTING);
        case ImGuiMouseCursor_NotAllowed: return LoadCursor(nullptr, IDC_NO);
        case ImGuiMouseCursor_Arrow:
        default:                          return LoadCursor(nullptr, IDC_ARROW);
        }
    }

    void SyncSecondaryViewportCursor()
    {
        ImGuiContext* context = ImGui::GetCurrentContext();
        if (!context)
            return;

        const ImGuiIO& io = ImGui::GetIO();
        if (!(io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable))
            return;

        const ImGuiID hoveredViewportId = io.MouseHoveredViewport;
        if (!hoveredViewportId)
            return;

        ImGuiViewport* hoveredViewport = ImGui::FindViewportByID(hoveredViewportId);
        ImGuiViewport* mainViewport = ImGui::GetMainViewport();

        // The main HWND belongs to MeowTV's Win32 thread and keeps using the
        // existing Renderer -> Window cursor bridge. Secondary viewport HWNDs
        // belong to this render thread, so apply Dear ImGui's cursor request
        // directly here. This preserves NoMouseCursorChange globally without
        // forcing every platform viewport to stay on the arrow cursor.
        if (!hoveredViewport || hoveredViewport == mainViewport || !hoveredViewport->PlatformHandle)
        {
            return;
        }

        const ImGuiMouseCursor cursor = io.MouseDrawCursor ? ImGuiMouseCursor_None : ImGui::GetMouseCursor();

        SetCursor(NativeImGuiCursor(cursor));
    }
}

namespace MeowTV
{
    ImGuiViewportBackend::~ImGuiViewportBackend()
    {
        Shutdown();
    }

    bool ImGuiViewportBackend::Initialize(GraphicsDevice& device)
    {
        if (IsInitialized())
            return true;

        if (!device.IsCreated() || !ImGui::GetCurrentContext())
            return false;

        ImGuiPlatformIO& platformIO = ImGui::GetPlatformIO();

        // These are the same four raw Win32+OpenGL hooks used by Dear ImGui's
        // official example_win32_opengl3 multi-viewport implementation.
        if (platformIO.Renderer_CreateWindow ||
            platformIO.Renderer_DestroyWindow ||
            platformIO.Renderer_SwapBuffers ||
            platformIO.Platform_RenderWindow)
        {
            return false;
        }

        m_Device = &device;
        g_GraphicsDevice = m_Device;

        platformIO.Renderer_CreateWindow = RendererCreateWindow;
        platformIO.Renderer_DestroyWindow = RendererDestroyWindow;
        platformIO.Renderer_SwapBuffers = RendererSwapBuffers;
        platformIO.Platform_RenderWindow = PlatformRenderWindow;

        return true;
    }

    void ImGuiViewportBackend::Shutdown()
    {
        if (!IsInitialized())
            return;

        // Destroy secondary HWND/HDC pairs while the Win32 and OpenGL ImGui
        // backends are still alive and our renderer hooks are still installed.
        ImGui::DestroyPlatformWindows();

        ImGuiPlatformIO& platformIO = ImGui::GetPlatformIO();

        if (platformIO.Renderer_CreateWindow == RendererCreateWindow)
            platformIO.Renderer_CreateWindow = nullptr;

        if (platformIO.Renderer_DestroyWindow == RendererDestroyWindow)
            platformIO.Renderer_DestroyWindow = nullptr;

        if (platformIO.Renderer_SwapBuffers == RendererSwapBuffers)
            platformIO.Renderer_SwapBuffers = nullptr;

        if (platformIO.Platform_RenderWindow == PlatformRenderWindow)
            platformIO.Platform_RenderWindow = nullptr;

        // Windows automatically detaches thread input when either attached
        // thread exits. Application::Run() joins the render thread before
        // ImGuiManager::Shutdown(), so there is nothing to detach here.
        m_InputQueuesAttached = false;
        m_MainThreadId = 0;
        m_RenderThreadId = 0;
        g_GraphicsDevice = nullptr;
        m_Device = nullptr;
    }

    void ImGuiViewportBackend::AttachInputQueues()
    {
        if (m_InputQueuesAttached)
            return;

        ImGuiViewport* mainViewport = ImGui::GetMainViewport();
        const HWND mainWindow = mainViewport
            ? static_cast<HWND>(mainViewport->PlatformHandleRaw)
            : nullptr;

        if (!mainWindow)
            return;

        m_MainThreadId = GetWindowThreadProcessId(mainWindow, nullptr);
        m_RenderThreadId = GetCurrentThreadId();

        if (!m_MainThreadId || !m_RenderThreadId)
            return;

        if (m_MainThreadId == m_RenderThreadId)
        {
            m_InputQueuesAttached = true;
            return;
        }

        // PeekMessage creates this thread's Win32 message queue if it does not
        // exist yet. Dear ImGui's official example has the main HWND and every
        // platform HWND on one input thread. MeowTV deliberately keeps the main
        // HWND on another thread so native drag/resize cannot block video.
        // AttachThreadInput gives both HWND-owning threads the same activation,
        // keyboard-focus, capture and mouse-activation semantics while retaining
        // that rendering architecture.
        MSG message{};
        PeekMessageW(&message, nullptr, 0, 0, PM_NOREMOVE);

        m_InputQueuesAttached = AttachThreadInput(m_MainThreadId, m_RenderThreadId, TRUE) != FALSE;
    }

    void ImGuiViewportBackend::ProcessEvents()
    {
        if (!IsInitialized())
            return;

        AttachInputQueues();

        // Match example_win32_opengl3: dispatch every message belonging to the
        // thread that owns Dear ImGui's secondary platform HWNDs and let
        // imgui_impl_win32 handle activation/focus naturally.
        MSG message{};

        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
        {
            // Secondary viewport windows should not post WM_QUIT, but don't let
            // an accidental thread-quit message terminate MeowTV's main HWND
            // loop either.
            if (message.message == WM_QUIT)
                continue;

            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }

    void ImGuiViewportBackend::RenderPlatformWindows()
    {
        if (!IsInitialized())
            return;

        // ImGuiConfigFlags_NoMouseCursorChange is required for MeowTV's main
        // HWND because that window lives on another thread. Apply the requested
        // cursor ourselves only for secondary ImGui platform HWNDs, which are
        // owned by this render thread.
        SyncSecondaryViewportCursor();

        ImGui::UpdatePlatformWindows();
        ImGui::RenderPlatformWindowsDefault();

        // RenderPlatformWindowsDefault() switches the single HGLRC between the
        // viewport HDCs. Always restore MeowTV's main surface before the main
        // window is presented or libmpv renders the next frame.
        m_Device->MakeCurrent();
    }

    bool ImGuiViewportBackend::IsInitialized() const
    {
        return m_Device != nullptr;
    }
}
