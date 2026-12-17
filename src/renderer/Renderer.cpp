#include "Renderer.hpp"
#include <imgui.h>

namespace
{
    MeowTV::WindowCursor ToWindowCursor(ImGuiMouseCursor cursor)
    {
        switch (cursor)
        {
        case ImGuiMouseCursor_None:
            return MeowTV::WindowCursor::None;
        case ImGuiMouseCursor_TextInput:
            return MeowTV::WindowCursor::TextInput;
        case ImGuiMouseCursor_ResizeAll:
            return MeowTV::WindowCursor::ResizeAll;
        case ImGuiMouseCursor_ResizeNS:
            return MeowTV::WindowCursor::ResizeNS;
        case ImGuiMouseCursor_ResizeEW:
            return MeowTV::WindowCursor::ResizeEW;
        case ImGuiMouseCursor_ResizeNESW:
            return MeowTV::WindowCursor::ResizeNESW;
        case ImGuiMouseCursor_ResizeNWSE:
            return MeowTV::WindowCursor::ResizeNWSE;
        case ImGuiMouseCursor_Hand:
            return MeowTV::WindowCursor::Hand;
        case ImGuiMouseCursor_Wait:
            return MeowTV::WindowCursor::Wait;
        case ImGuiMouseCursor_Progress:
            return MeowTV::WindowCursor::Progress;
        case ImGuiMouseCursor_NotAllowed:
            return MeowTV::WindowCursor::NotAllowed;
        case ImGuiMouseCursor_Arrow:
        default:
            return MeowTV::WindowCursor::Arrow;
        }
    }
}

namespace MeowTV
{
    bool Renderer::Initialize(std::string_view title, std::uint32_t width, std::uint32_t height)
    {
        // Match Dear ImGui's official raw Win32+OpenGL multi-viewport setup.
        // This must happen before any HWND is created so platform windows and
        // the main window use the same DPI-awareness model.
        ImGuiManager::EnableDpiAwareness();

        if (!m_Window.Create(title, width, height))
            return false;

        m_Window.SetListener(this);

        // GraphicsDevice only owns native graphics resources. It no longer
        // depends on Window itself; the HWND is the only native handle it needs.
        if (!m_Device.Create(m_Window.Handle()))
        {
            Shutdown();
            return false;
        }

        ImGuiManagerConfig imguiConfig;
        imguiConfig.FontSize = 17.0f;
        imguiConfig.EnableViewports = true;

        if (!m_ImGuiManager.Initialize(m_Window.Handle(), m_Device, imguiConfig))
        {
            Shutdown();
            return false;
        }

        return true;
    }

    void Renderer::Shutdown()
    {
        m_Window.SetListener(nullptr);

        // ImGui's OpenGL backend must be destroyed while our context is
        // current. Application::Shutdown() normally arrives with the context
        // already current, but MakeCurrent() also makes this routine safe after
        // a partially completed initialization.
        m_Device.MakeCurrent();
        m_ImGuiManager.Shutdown();

        m_Device.Destroy();
        m_Window.Destroy();
    }

    bool Renderer::ProcessEvents()
    {
        // This stays on the HWND thread. During native move/resize Windows may
        // block this thread inside DefWindowProc, while the render thread keeps
        // running independently with the OpenGL context.
        return m_Window.WaitForEvents();
    }

    bool Renderer::MakeCurrent()
    {
        return m_Device.MakeCurrent();
    }

    bool Renderer::ReleaseCurrent()
    {
        return m_Device.ReleaseCurrent();
    }

    void Renderer::BeginFrame()
    {
        m_ImGuiManager.BeginFrame();
    }

    void Renderer::EndFrame()
    {
        SyncMouseCursor();

        m_ImGuiManager.EndFrame();
        m_Device.Present();
    }

    void Renderer::SyncMouseCursor()
    {
        const ImGuiIO& io = ImGui::GetIO();
        const ImGuiMouseCursor cursor =
            io.MouseDrawCursor
                ? ImGuiMouseCursor_None
                : ImGui::GetMouseCursor();

        m_Window.SetMouseCursor(ToWindowCursor(cursor));
    }

    Window& Renderer::GetWindow()
    {
        return m_Window;
    }

    const Window& Renderer::GetWindow() const
    {
        return m_Window;
    }

    bool Renderer::OnWindowMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, LRESULT& result)
    {
        (void)result;

        // WndProc only produces input events. ImGui consumes them later from
        // the render thread in ImGuiManager::BeginFrame().
        m_ImGuiManager.QueueWindowMessage(hwnd, msg, wParam, lParam);

        return false;
    }
}
