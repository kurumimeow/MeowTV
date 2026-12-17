#include "GraphicsDevice.hpp"
#include "OpenGL.hpp"
#include <GL/gl.h>

namespace
{
    inline constexpr int WglContextMajorVersionArb = 0x2091;
    inline constexpr int WglContextMinorVersionArb = 0x2092;
    inline constexpr int WglContextProfileMaskArb = 0x9126;
    inline constexpr int WglContextCompatibilityProfileBitArb = 0x00000002;

    inline constexpr int OpenGLMajorVersion = 3;
    inline constexpr int OpenGLMinorVersion = 3;

    using CreateContextAttribsProc = HGLRC(WINAPI*)(
        HDC deviceContext,
        HGLRC shareContext,
        const int* attributes);
}

namespace MeowTV
{
    GraphicsDevice::~GraphicsDevice()
    {
        Destroy();
    }

    bool GraphicsDevice::Create(HWND window)
    {
        Destroy();

        if (!window)
            return false;

        m_Window = window;
        m_DeviceContext = GetDC(m_Window);

        if (!m_DeviceContext)
        {
            Destroy();
            return false;
        }

        if (!ConfigurePixelFormat() ||
            !CreateContext() ||
            !OpenGL::LoadFunctions())
        {
            Destroy();
            return false;
        }

        LoadExtensions();
        ApplyDefaultState();
        return true;
    }

    void GraphicsDevice::Destroy()
    {
        ReleaseCurrent();

        if (m_Context)
        {
            wglDeleteContext(m_Context);
            m_Context = nullptr;
        }

        if (m_DeviceContext && m_Window)
        {
            ReleaseDC(m_Window, m_DeviceContext);
            m_DeviceContext = nullptr;
        }

        m_Window = nullptr;
        m_SwapInterval = nullptr;
        m_CurrentSwapInterval = -1;
    }

    bool GraphicsDevice::MakeCurrent() const
    {
        if (!IsCreated())
            return false;

        if (IsCurrent())
            return true;

        return wglMakeCurrent(m_DeviceContext, m_Context) == TRUE;
    }

    bool GraphicsDevice::MakeCurrent(const ViewportSurface& surface) const
    {
        if (!m_Context || !surface.DeviceContext)
            return false;

        if (wglGetCurrentContext() == m_Context &&
            wglGetCurrentDC() == surface.DeviceContext)
        {
            return true;
        }

        return wglMakeCurrent(surface.DeviceContext, m_Context) == TRUE;
    }

    bool GraphicsDevice::ReleaseCurrent() const
    {
        if (!m_Context)
            return true;

        // A WGL context can only be released by the thread that currently
        // owns it. If this thread does not own our context, there is nothing
        // for it to release.
        if (wglGetCurrentContext() != m_Context)
            return true;

        return wglMakeCurrent(nullptr, nullptr) == TRUE;
    }

    bool GraphicsDevice::IsCurrent() const
    {
        return IsCreated() &&
            wglGetCurrentContext() == m_Context &&
            wglGetCurrentDC() == m_DeviceContext;
    }

    bool GraphicsDevice::IsCreated() const
    {
        return m_Window && m_DeviceContext && m_Context;
    }

    bool GraphicsDevice::CreateViewportSurface(
        HWND window,
        ViewportSurface& surface) const
    {
        surface = {};

        if (!IsCreated() || !window)
            return false;

        HDC deviceContext = GetDC(window);
        if (!deviceContext)
            return false;

        // A single WGL context may be switched between multiple window DCs as
        // long as their pixel formats match. Use the exact format selected for
        // MeowTV's main OpenGL window instead of choosing a second format that
        // merely looks equivalent.
        const int pixelFormat = GetPixelFormat(m_DeviceContext);
        if (pixelFormat == 0)
        {
            ReleaseDC(window, deviceContext);
            return false;
        }

        PIXELFORMATDESCRIPTOR descriptor{};
        descriptor.nSize = sizeof(descriptor);

        if (!DescribePixelFormat(
                m_DeviceContext,
                pixelFormat,
                sizeof(descriptor),
                &descriptor))
        {
            ReleaseDC(window, deviceContext);
            return false;
        }

        const int existingPixelFormat = GetPixelFormat(deviceContext);

        if (existingPixelFormat == 0)
        {
            if (!SetPixelFormat(
                    deviceContext,
                    pixelFormat,
                    &descriptor))
            {
                ReleaseDC(window, deviceContext);
                return false;
            }
        }
        else if (existingPixelFormat != pixelFormat)
        {
            ReleaseDC(window, deviceContext);
            return false;
        }

        surface.Window = window;
        surface.DeviceContext = deviceContext;
        return true;
    }

    void GraphicsDevice::DestroyViewportSurface(ViewportSurface& surface) const
    {
        if (!surface.Window || !surface.DeviceContext)
        {
            surface = {};
            return;
        }

        // If the viewport being destroyed is currently bound, return the WGL
        // context to the main MeowTV surface before releasing its DC.
        if (wglGetCurrentContext() == m_Context &&
            wglGetCurrentDC() == surface.DeviceContext)
        {
            MakeCurrent();
        }

        ReleaseDC(surface.Window, surface.DeviceContext);
        surface = {};
    }

    void GraphicsDevice::SetVSync(bool enabled)
    {
        if (m_VSync == enabled)
            return;

        m_VSync = enabled;
        m_CurrentSwapInterval = -1;
    }

    bool GraphicsDevice::VSync() const
    {
        return m_VSync;
    }

    void GraphicsDevice::Present()
    {
        if (!m_DeviceContext)
            return;

        ApplySwapInterval();
        SwapBuffers(m_DeviceContext);
    }

    void GraphicsDevice::Present(const ViewportSurface& surface) const
    {
        if (surface.DeviceContext)
            SwapBuffers(surface.DeviceContext);
    }

    PIXELFORMATDESCRIPTOR GraphicsDevice::DefaultPixelFormatDescriptor()
    {
        PIXELFORMATDESCRIPTOR descriptor{};
        descriptor.nSize = sizeof(descriptor);
        descriptor.nVersion = 1;
        descriptor.dwFlags =
            PFD_DRAW_TO_WINDOW |
            PFD_SUPPORT_OPENGL |
            PFD_DOUBLEBUFFER;
        descriptor.iPixelType = PFD_TYPE_RGBA;
        descriptor.cColorBits = 32;
        descriptor.cAlphaBits = 8;
        descriptor.cDepthBits = 24;
        descriptor.cStencilBits = 8;
        descriptor.iLayerType = PFD_MAIN_PLANE;
        return descriptor;
    }

    bool GraphicsDevice::ConfigurePixelFormat()
    {
        const PIXELFORMATDESCRIPTOR descriptor = DefaultPixelFormatDescriptor();

        const int pixelFormat = ChoosePixelFormat(m_DeviceContext, &descriptor);

        return pixelFormat != 0 &&
            SetPixelFormat(m_DeviceContext, pixelFormat, &descriptor) == TRUE;
    }

    bool GraphicsDevice::CreateContext()
    {
        HGLRC legacyContext = wglCreateContext(m_DeviceContext);

        if (!legacyContext)
            return false;

        if (!wglMakeCurrent(m_DeviceContext, legacyContext))
        {
            wglDeleteContext(legacyContext);
            return false;
        }

        const auto createContextAttribs =
            reinterpret_cast<CreateContextAttribsProc>(OpenGL::ResolveProcAddress("wglCreateContextAttribsARB"));

        // wglCreateContextAttribsARB is optional. The legacy context is a
        // valid fallback and, importantly, is already current at this point.
        if (!createContextAttribs)
        {
            m_Context = legacyContext;
            return true;
        }

        const int attributes[]
        {
            WglContextMajorVersionArb, OpenGLMajorVersion,
            WglContextMinorVersionArb, OpenGLMinorVersion,
            WglContextProfileMaskArb, WglContextCompatibilityProfileBitArb,
            0
        };

        HGLRC modernContext = createContextAttribs(m_DeviceContext, nullptr, attributes);

        if (!modernContext)
        {
            m_Context = legacyContext;
            return true;
        }

        // Match the previous bootstrap behavior: once a modern context was
        // created successfully, switch to it and discard the temporary one.
        wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(legacyContext);

        if (!wglMakeCurrent(m_DeviceContext, modernContext))
        {
            wglDeleteContext(modernContext);
            return false;
        }

        m_Context = modernContext;
        return true;
    }

    void GraphicsDevice::LoadExtensions()
    {
        m_SwapInterval =
            reinterpret_cast<SwapIntervalProc>(OpenGL::ResolveProcAddress("wglSwapIntervalEXT"));
    }

    void GraphicsDevice::ApplyDefaultState() const
    {
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
    }

    void GraphicsDevice::ApplySwapInterval()
    {
        if (!m_SwapInterval)
            return;

        const int requestedInterval = m_VSync ? 1 : 0;

        if (requestedInterval == m_CurrentSwapInterval)
            return;

        m_SwapInterval(requestedInterval);
        m_CurrentSwapInterval = requestedInterval;
    }
}
