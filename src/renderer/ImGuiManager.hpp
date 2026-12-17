#pragma once
#include <filesystem>
#include <Windows.h>
#include "ImGuiInputQueue.hpp"
#include "ImGuiViewportBackend.hpp"

namespace MeowTV
{
    class GraphicsDevice;

    struct ImGuiManagerConfig
    {
        std::filesystem::path FontPath = "assets/fonts/Inter-Regular.ttf";

        float FontSize = 18.0f;
        float UiScale = 1.0f;

        bool EnableKeyboardNavigation = true;
        bool EnableDocking = true;
        bool EnableViewports = false;
        bool EnableDpiScaling = true;
    };

    class ImGuiManager final
    {
    public:
        ImGuiManager() = default;
        ~ImGuiManager();

        ImGuiManager(const ImGuiManager&) = delete;
        ImGuiManager& operator=(const ImGuiManager&) = delete;

        static void EnableDpiAwareness();

        bool Initialize(HWND window, GraphicsDevice& graphicsDevice, const ImGuiManagerConfig& config = {});

        void Shutdown();

        void QueueWindowMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

        void BeginFrame();
        void EndFrame();

    private:
        bool IsInitialized() const;
        void ConfigureIO();

    private:
        ImGuiManagerConfig m_Config;
        HWND m_Window = nullptr;
        float m_StyleDpiScale = 1.0f;
        ImGuiInputQueue m_Input;
        ImGuiViewportBackend m_ViewportBackend;

        bool m_ContextCreated = false;
        bool m_Win32Initialized = false;
        bool m_OpenGLInitialized = false;
    };
}
