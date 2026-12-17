#pragma once
#include <cstdint>

struct mpv_render_context;

namespace MeowTV
{
    // Owns the OpenGL texture/framebuffer that libmpv renders into.
    // All methods must run while MeowTV's WGL context is current.
    class MPVRenderTarget final
    {
    public:
        MPVRenderTarget() = default;
        ~MPVRenderTarget();

        MPVRenderTarget(const MPVRenderTarget&) = delete;
        MPVRenderTarget& operator=(const MPVRenderTarget&) = delete;

        bool Resize(int width, int height);
        void Destroy();
        void Clear();
        void MarkDirty();

        bool IsReady() const;
        bool IsDirty() const;
        std::uintptr_t Texture() const;

        // Clears the complete target first, then optionally asks libmpv to
        // composite its current frame into it. Render() restores the OpenGL
        // state that Dear ImGui expects before returning.
        void Render(mpv_render_context* context, bool renderMpvFrame);

    private:
        unsigned int m_Texture = 0;
        unsigned int m_Framebuffer = 0;
        int m_Width = 0;
        int m_Height = 0;
        bool m_Dirty = false;
    };
}
