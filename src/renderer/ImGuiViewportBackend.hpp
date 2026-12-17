#pragma once
#include <Windows.h>

namespace MeowTV
{
    class GraphicsDevice;

    // Raw Win32 + OpenGL needs a very small renderer bridge for Dear ImGui
    // multi-viewports. The Win32 backend owns/handles the secondary HWNDs;
    // this class only attaches an HDC to each viewport and makes MeowTV's
    // existing HGLRC current on the appropriate surface while ImGui renders.
    class ImGuiViewportBackend final
    {
    public:
        ImGuiViewportBackend() = default;
        ~ImGuiViewportBackend();

        ImGuiViewportBackend(const ImGuiViewportBackend&) = delete;
        ImGuiViewportBackend& operator=(const ImGuiViewportBackend&) = delete;

        bool Initialize(GraphicsDevice& device);
        void Shutdown();

        // Secondary ImGui viewport HWNDs are created on the render thread, so
        // their Win32 message queue belongs to that thread as well. Pump it
        // without blocking before starting the next ImGui frame.
        void ProcessEvents();

        // Called after the main viewport draw data has been rendered. Dear
        // ImGui creates/moves/resizes platform windows and renders them here.
        void RenderPlatformWindows();

        bool IsInitialized() const;

    private:
        void AttachInputQueues();

        GraphicsDevice* m_Device = nullptr;
        DWORD m_MainThreadId = 0;
        DWORD m_RenderThreadId = 0;
        bool m_InputQueuesAttached = false;
    };
}
