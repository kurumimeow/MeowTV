#include "ImGuiManager.hpp"
#include "GraphicsDevice.hpp"
#include "ImGuiFonts.hpp"
#include "ImGuiTheme.hpp"
#include <backends/imgui_impl_opengl3.h>
#include <backends/imgui_impl_win32.h>
#include <imgui.h>
#include <cstdlib>

namespace MeowTV
{
    void ImGuiManager::EnableDpiAwareness()
    {
        ImGui_ImplWin32_EnableDpiAwareness();
    }

    ImGuiManager::~ImGuiManager()
    {
        Shutdown();
    }

    bool ImGuiManager::Initialize(HWND window, GraphicsDevice& graphicsDevice, const ImGuiManagerConfig& config)
    {
        if (IsInitialized())
            return true;

        if (!window || !graphicsDevice.IsCreated())
            return false;

        m_Config = config;
        m_Window = window;
        const UINT initialDpi = m_Config.EnableDpiScaling
            ? GetDpiForWindow(m_Window)
            : 96u;
        m_StyleDpiScale = initialDpi > 0
            ? static_cast<float>(initialDpi) / 96.0f
            : 1.0f;

        IMGUI_CHECKVERSION();

        ImGui::CreateContext();
        m_ContextCreated = true;

        ConfigureIO();
        ApplyImGuiTheme(m_Config.UiScale * m_StyleDpiScale);
        LoadImGuiFonts(m_Config.FontPath, m_Config.FontSize);

        // Use the raw Win32+OpenGL initialization path. This makes the Win32
        // backend register/configure its platform-window class appropriately
        // for WGL multi-viewports.
        if (!ImGui_ImplWin32_InitForOpenGL(window))
        {
            Shutdown();
            return false;
        }

        m_Win32Initialized = true;

        if (!ImGui_ImplOpenGL3_Init("#version 330"))
        {
            Shutdown();
            return false;
        }

        m_OpenGLInitialized = true;

        if (m_Config.EnableViewports && !m_ViewportBackend.Initialize(graphicsDevice))
        {
            Shutdown();
            return false;
        }

        return true;
    }

    void ImGuiManager::Shutdown()
    {
        m_ViewportBackend.Shutdown();

        if (m_OpenGLInitialized)
        {
            ImGui_ImplOpenGL3_Shutdown();
            m_OpenGLInitialized = false;
        }

        if (m_Win32Initialized)
        {
            ImGui_ImplWin32_Shutdown();
            m_Win32Initialized = false;
        }

        if (m_ContextCreated)
        {
            const ImGuiIO& io = ImGui::GetIO();
            if (io.IniFilename && *io.IniFilename != '\0')
                ImGui::SaveIniSettingsToDisk(io.IniFilename);

            ImGui::DestroyContext();
            m_ContextCreated = false;
        }

        m_Window = nullptr;
        m_StyleDpiScale = 1.0f;
    }

    void ImGuiManager::QueueWindowMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        m_Input.Queue(window, message, wParam, lParam);
    }

    void ImGuiManager::BeginFrame()
    {
        if (!IsInitialized())
            return;

        // Main-HWND messages are produced on MeowTV's Win32 thread and queued
        // for ImGui. Secondary viewport HWNDs belong to this render thread and
        // therefore have a separate thread message queue which we pump here.
        if (m_ViewportBackend.IsInitialized())
            m_ViewportBackend.ProcessEvents();

        m_Input.Process();

        if (m_Config.EnableDpiScaling && m_Window && IsWindow(m_Window))
        {
            const UINT dpi = GetDpiForWindow(m_Window);
            const float dpiScale = dpi > 0
                ? static_cast<float>(dpi) / 96.0f
                : 1.0f;

            if (std::abs(dpiScale - m_StyleDpiScale) > 0.001f)
            {
                m_StyleDpiScale = dpiScale;
                ApplyImGuiTheme(m_Config.UiScale * m_StyleDpiScale);
            }
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
    }

    void ImGuiManager::EndFrame()
    {
        if (!IsInitialized())
            return;

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        if (m_ViewportBackend.IsInitialized())
            m_ViewportBackend.RenderPlatformWindows();
    }

    bool ImGuiManager::IsInitialized() const
    {
        return m_ContextCreated &&
            m_Win32Initialized &&
            m_OpenGLInitialized;
    }

    void ImGuiManager::ConfigureIO()
    {
        ImGuiIO& io = ImGui::GetIO();

        // The main HWND belongs to the Win32 thread, while ImGui runs on the
        // render thread. Renderer mirrors ImGui's cursor request back to Window
        // so SetCursor() remains on the HWND thread. Secondary viewport HWNDs
        // are handled directly by ImGui's Win32 backend on the render thread.
        io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;

        if (m_Config.EnableKeyboardNavigation)
            io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

        if (m_Config.EnableDocking)
            io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

        if (m_Config.EnableViewports)
            io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;

        io.ConfigDpiScaleFonts = m_Config.EnableDpiScaling;
        io.ConfigDpiScaleViewports = m_Config.EnableDpiScaling;

        io.IniFilename = "meowtv_imgui.ini";
    }
}
