#include "MPVRenderTarget.hpp"
#include "../../renderer/OpenGL.hpp"
#include <mpv/render.h>
#include <mpv/render_gl.h>
#include <algorithm>

namespace
{
    struct OpenGLClearState
    {
        GLint Framebuffer = 0;
        GLint Viewport[4]{};
        GLint ScissorBox[4]{};
        GLboolean ScissorEnabled = GL_FALSE;
        GLboolean ColorMask[4]{ GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE };
        GLfloat ClearColor[4]{};
    };

    OpenGLClearState CaptureOpenGLClearState()
    {
        OpenGLClearState state;

        glGetIntegerv(MeowTV::OpenGL::FramebufferBinding, &state.Framebuffer);
        glGetIntegerv(GL_VIEWPORT, state.Viewport);
        glGetIntegerv(GL_SCISSOR_BOX, state.ScissorBox);
        state.ScissorEnabled = glIsEnabled(GL_SCISSOR_TEST);
        glGetBooleanv(GL_COLOR_WRITEMASK, state.ColorMask);
        glGetFloatv(GL_COLOR_CLEAR_VALUE, state.ClearColor);

        return state;
    }

    void RestoreOpenGLClearState(const OpenGLClearState& state)
    {
        MeowTV::OpenGL::BindFramebuffer(
            MeowTV::OpenGL::Framebuffer,
            static_cast<GLuint>(std::max(0, state.Framebuffer)));

        glViewport(
            state.Viewport[0],
            state.Viewport[1],
            state.Viewport[2],
            state.Viewport[3]);

        glScissor(
            state.ScissorBox[0],
            state.ScissorBox[1],
            state.ScissorBox[2],
            state.ScissorBox[3]);

        if (state.ScissorEnabled == GL_TRUE)
            glEnable(GL_SCISSOR_TEST);
        else
            glDisable(GL_SCISSOR_TEST);

        glColorMask(
            state.ColorMask[0],
            state.ColorMask[1],
            state.ColorMask[2],
            state.ColorMask[3]);

        glClearColor(
            state.ClearColor[0],
            state.ClearColor[1],
            state.ClearColor[2],
            state.ClearColor[3]);
    }

    void ClearFramebuffer(GLuint framebuffer, int width, int height)
    {
        if (!framebuffer || width <= 0 || height <= 0)
            return;

        MeowTV::OpenGL::BindFramebuffer(
            MeowTV::OpenGL::Framebuffer,
            framebuffer);

        // ImGui's OpenGL backend normally leaves GL_SCISSOR_TEST enabled.
        // glClear() obeys the scissor rectangle, so failing to disable it can
        // leave old subtitle pixels in the texture after a seek.
        glDisable(GL_SCISSOR_TEST);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glViewport(0, 0, width, height);
        glClearColor(0.005f, 0.008f, 0.014f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
    }
}

namespace MeowTV
{
    MPVRenderTarget::~MPVRenderTarget()
    {
        Destroy();
    }

    bool MPVRenderTarget::Resize(int width, int height)
    {
        width = std::max(1, width);
        height = std::max(1, height);

        if (IsReady() && width == m_Width && height == m_Height)
            return true;

        if (!m_Texture)
        {
            glGenTextures(1, &m_Texture);
            if (!m_Texture)
                return false;
        }

        glBindTexture(GL_TEXTURE_2D, m_Texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, OpenGL::ClampToEdge);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, OpenGL::ClampToEdge);
        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            OpenGL::Rgba8,
            width,
            height,
            0,
            GL_RGBA,
            GL_UNSIGNED_BYTE,
            nullptr);
        glBindTexture(GL_TEXTURE_2D, 0);

        if (!m_Framebuffer)
            OpenGL::GenFramebuffers(1, &m_Framebuffer);

        if (!m_Framebuffer)
            return false;

        GLint previousFramebuffer = 0;
        glGetIntegerv(OpenGL::FramebufferBinding, &previousFramebuffer);

        OpenGL::BindFramebuffer(OpenGL::Framebuffer, m_Framebuffer);
        OpenGL::FramebufferTexture2D(
            OpenGL::Framebuffer,
            OpenGL::ColorAttachment0,
            GL_TEXTURE_2D,
            m_Texture,
            0);

        const bool complete =
            OpenGL::CheckFramebufferStatus(OpenGL::Framebuffer) ==
            OpenGL::FramebufferComplete;

        OpenGL::BindFramebuffer(
            OpenGL::Framebuffer,
            static_cast<GLuint>(std::max(0, previousFramebuffer)));

        if (!complete)
            return false;

        m_Width = width;
        m_Height = height;
        m_Dirty = true;
        Clear();
        return true;
    }

    void MPVRenderTarget::Destroy()
    {
        if (m_Framebuffer && OpenGL::DeleteFramebuffers)
        {
            OpenGL::DeleteFramebuffers(1, &m_Framebuffer);
            m_Framebuffer = 0;
        }

        if (m_Texture)
        {
            glDeleteTextures(1, &m_Texture);
            m_Texture = 0;
        }

        m_Width = 0;
        m_Height = 0;
        m_Dirty = false;
    }

    void MPVRenderTarget::Clear()
    {
        if (!IsReady())
            return;

        const OpenGLClearState previousState = CaptureOpenGLClearState();
        ClearFramebuffer(m_Framebuffer, m_Width, m_Height);
        RestoreOpenGLClearState(previousState);
    }

    void MPVRenderTarget::MarkDirty()
    {
        m_Dirty = true;
    }

    bool MPVRenderTarget::IsReady() const
    {
        return m_Texture != 0 &&
            m_Framebuffer != 0 &&
            m_Width > 0 &&
            m_Height > 0;
    }

    bool MPVRenderTarget::IsDirty() const
    {
        return m_Dirty;
    }

    std::uintptr_t MPVRenderTarget::Texture() const
    {
        return static_cast<std::uintptr_t>(m_Texture);
    }

    void MPVRenderTarget::Render(
        mpv_render_context* context,
        bool renderMpvFrame)
    {
        if (!context || !IsReady())
            return;

        const OpenGLClearState previousState = CaptureOpenGLClearState();

        // Always clear the full texture before libmpv composites the next
        // frame so subtitle pixels from an older timestamp cannot survive.
        ClearFramebuffer(m_Framebuffer, m_Width, m_Height);

        if (renderMpvFrame)
        {
            mpv_opengl_fbo framebuffer{};
            framebuffer.fbo = static_cast<int>(m_Framebuffer);
            framebuffer.w = m_Width;
            framebuffer.h = m_Height;
            framebuffer.internal_format = OpenGL::Rgba8;

            // The framebuffer texture is vertically flipped when sampled by
            // ImGui, so keep libmpv's OpenGL render orientation enabled here.
            int flipY = 1;

            mpv_render_param parameters[]
            {
                { MPV_RENDER_PARAM_OPENGL_FBO, &framebuffer },
                { MPV_RENDER_PARAM_FLIP_Y, &flipY },
                { MPV_RENDER_PARAM_INVALID, nullptr }
            };

            mpv_render_context_render(context, parameters);
        }

        RestoreOpenGLClearState(previousState);
        m_Dirty = false;
    }
}
