#pragma once
#include <Windows.h>

namespace MeowTV
{
    class GraphicsDevice final
    {
    public:
        struct ViewportSurface
        {
            HWND Window{};
            HDC DeviceContext{};
        };

        GraphicsDevice() = default;
        ~GraphicsDevice();

        GraphicsDevice(const GraphicsDevice&) = delete;
        GraphicsDevice& operator=(const GraphicsDevice&) = delete;

        bool Create(HWND window);
        void Destroy();

        bool MakeCurrent() const;
        bool MakeCurrent(const ViewportSurface& surface) const;
        bool ReleaseCurrent() const;
        bool IsCurrent() const;
        bool IsCreated() const;

        bool CreateViewportSurface(HWND window, ViewportSurface& surface) const;
        void DestroyViewportSurface(ViewportSurface& surface) const;

        void SetVSync(bool enabled);
        bool VSync() const;

        void Present();
        void Present(const ViewportSurface& surface) const;

    private:
        using SwapIntervalProc = BOOL(WINAPI*)(int interval);

        static PIXELFORMATDESCRIPTOR DefaultPixelFormatDescriptor();

        bool ConfigurePixelFormat();
        bool CreateContext();
        void LoadExtensions();
        void ApplyDefaultState() const;
        void ApplySwapInterval();

    private:
        HWND m_Window{};
        HDC m_DeviceContext{};
        HGLRC m_Context{};
        SwapIntervalProc m_SwapInterval{};

        bool m_VSync = true;
        int m_CurrentSwapInterval = -1;
    };
}
