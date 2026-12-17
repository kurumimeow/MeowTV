#pragma once
#include "Window.hpp"
#include "IWindowListener.hpp"
#include "GraphicsDevice.hpp"
#include "ImGuiManager.hpp"
#include <cstdint>
#include <string_view>

namespace MeowTV
{
    class Renderer final : public IWindowListener
    {
    public:
        Renderer() = default;
        ~Renderer() = default;

        Renderer(const Renderer&) = delete;
        Renderer& operator=(const Renderer&) = delete;

        bool Initialize(std::string_view title, std::uint32_t width, std::uint32_t height);
        void Shutdown();

        bool ProcessEvents();

        // The OpenGL context is created on the HWND thread during Initialize(),
        // then explicitly released and acquired by the render thread in
        // Application::Run(). Keep that ownership transfer explicit.
        bool MakeCurrent();
        bool ReleaseCurrent();

        void BeginFrame();
        void EndFrame();

        Window& GetWindow();
        const Window& GetWindow() const;

    private:
        bool OnWindowMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, LRESULT& result) override;

        void SyncMouseCursor();

    private:
        Window m_Window;
        GraphicsDevice m_Device;
        ImGuiManager m_ImGuiManager;
    };
}
