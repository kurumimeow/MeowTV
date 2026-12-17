#include "OpenGL.hpp"
#include <cstdint>

namespace
{
    bool IsInvalidWglAddress(void* address)
    {
        const auto value = reinterpret_cast<std::uintptr_t>(address);
        return address == nullptr || value == 1 || value == 2 || value == 3 || value == static_cast<std::uintptr_t>(-1);
    }

    template <typename T>
    bool LoadFunction(T& function, const char* name)
    {
        function = reinterpret_cast<T>(MeowTV::OpenGL::ResolveProcAddress(name));
        return function != nullptr;
    }
}

namespace MeowTV::OpenGL
{
    GenFramebuffersProc GenFramebuffers = nullptr;
    BindFramebufferProc BindFramebuffer = nullptr;
    FramebufferTexture2DProc FramebufferTexture2D = nullptr;
    CheckFramebufferStatusProc CheckFramebufferStatus = nullptr;
    DeleteFramebuffersProc DeleteFramebuffers = nullptr;

    void* ResolveProcAddress(const char* name)
    {
        if (!name || *name == '\0')
            return nullptr;

        void* address = reinterpret_cast<void*>(wglGetProcAddress(name));
        if (!IsInvalidWglAddress(address))
            return address;

        static HMODULE openGlModule = LoadLibraryW(L"opengl32.dll");
        if (!openGlModule)
            return nullptr;

        return reinterpret_cast<void*>(::GetProcAddress(openGlModule, name));
    }

    bool LoadFunctions()
    {
        return LoadFunction(GenFramebuffers, "glGenFramebuffers") &&
            LoadFunction(BindFramebuffer, "glBindFramebuffer") &&
            LoadFunction(FramebufferTexture2D, "glFramebufferTexture2D") &&
            LoadFunction(CheckFramebufferStatus, "glCheckFramebufferStatus") &&
            LoadFunction(DeleteFramebuffers, "glDeleteFramebuffers");
    }
}
