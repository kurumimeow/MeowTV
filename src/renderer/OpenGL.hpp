#pragma once
#include <Windows.h>
#include <GL/gl.h>

namespace MeowTV::OpenGL
{
    inline constexpr GLenum Framebuffer = 0x8D40;
    inline constexpr GLenum FramebufferBinding = 0x8CA6;
    inline constexpr GLenum ColorAttachment0 = 0x8CE0;
    inline constexpr GLenum FramebufferComplete = 0x8CD5;
    inline constexpr GLenum Rgba8 = 0x8058;
    inline constexpr GLenum ClampToEdge = 0x812F;

    using GenFramebuffersProc = void (APIENTRY*)(
        GLsizei count,
        GLuint* framebuffers);

    using BindFramebufferProc = void (APIENTRY*)(
        GLenum target,
        GLuint framebuffer);

    using FramebufferTexture2DProc = void (APIENTRY*)(
        GLenum target,
        GLenum attachment,
        GLenum textureTarget,
        GLuint texture,
        GLint level);

    using CheckFramebufferStatusProc = GLenum(APIENTRY*)(
        GLenum target);

    using DeleteFramebuffersProc = void (APIENTRY*)(
        GLsizei count,
        const GLuint* framebuffers);

    extern GenFramebuffersProc GenFramebuffers;
    extern BindFramebufferProc BindFramebuffer;
    extern FramebufferTexture2DProc FramebufferTexture2D;
    extern CheckFramebufferStatusProc CheckFramebufferStatus;
    extern DeleteFramebuffersProc DeleteFramebuffers;

    void* ResolveProcAddress(const char* name);
    bool LoadFunctions();
}