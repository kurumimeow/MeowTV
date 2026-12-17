#include "PlaybackPresenter.hpp"
#include "Playback.hpp"
#include <algorithm>
#include <limits>
#include <Windows.h>
#include <dwmapi.h>

#pragma comment(lib, "dwmapi.lib")

#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif

#ifndef DWMWA_BORDER_COLOR
#define DWMWA_BORDER_COLOR 34
#endif

namespace
{
    constexpr ImGuiID FullscreenWindowClassId = 0x4D544653u; // 'MTFS'
    constexpr ImGuiID PictureInPictureWindowClassId = 0x4D545049u; // 'MTPI'

    const ImGuiPlatformMonitor* FindNearestMonitor(const ImVec2& windowPos, const ImVec2& windowSize)
    {
        const ImVec2 center(
            windowPos.x + windowSize.x * 0.5f,
            windowPos.y + windowSize.y * 0.5f);

        ImGuiPlatformIO& platformIO = ImGui::GetPlatformIO();

        const ImGuiPlatformMonitor* nearest = nullptr;
        float nearestDistanceSquared = std::numeric_limits<float>::max();

        for (int index = 0; index < platformIO.Monitors.Size; ++index)
        {
            const ImGuiPlatformMonitor& monitor = platformIO.Monitors[index];

            const float left = monitor.MainPos.x;
            const float top = monitor.MainPos.y;
            const float right = monitor.MainPos.x + monitor.MainSize.x;
            const float bottom = monitor.MainPos.y + monitor.MainSize.y;

            if (center.x >= left &&
                center.x < right &&
                center.y >= top &&
                center.y < bottom)
            {
                return &monitor;
            }

            const float nearestX = std::clamp(center.x, left, right);
            const float nearestY = std::clamp(center.y, top, bottom);
            const float dx = center.x - nearestX;
            const float dy = center.y - nearestY;
            const float distanceSquared = dx * dx + dy * dy;

            if (distanceSquared < nearestDistanceSquared)
            {
                nearestDistanceSquared = distanceSquared;
                nearest = &monitor;
            }
        }

        return nearest;
    }

    ImGuiWindowClass TemporaryPlayerWindowClass(ImGuiID classId, bool topMost)
    {
        ImGuiWindowClass windowClass{};
        windowClass.ClassId = classId;
        windowClass.DockingAllowUnclassed = false;
        windowClass.ViewportFlagsOverrideSet |=
            ImGuiViewportFlags_NoAutoMerge |
            ImGuiViewportFlags_NoDecoration |
            ImGuiViewportFlags_NoTaskBarIcon;

        if (topMost)
            windowClass.ViewportFlagsOverrideSet |= ImGuiViewportFlags_TopMost;
        else
            windowClass.ViewportFlagsOverrideClear |= ImGuiViewportFlags_TopMost;

        return windowClass;
    }

    void ApplyRoundedBorderlessPictureInPictureWindow(ImGuiViewport* viewport)
    {
        if (!viewport || !viewport->PlatformHandleRaw)
            return;

        const HWND hwnd = static_cast<HWND>(viewport->PlatformHandleRaw);
        if (!hwnd)
            return;

        const DWORD cornerPreference = 2u; // DWMWCP_ROUND
        DwmSetWindowAttribute(
            hwnd,
            DWMWA_WINDOW_CORNER_PREFERENCE,
            &cornerPreference,
            sizeof(cornerPreference));

        const COLORREF borderColor = static_cast<COLORREF>(0xFFFFFFFEu);
        DwmSetWindowAttribute(
            hwnd,
            DWMWA_BORDER_COLOR,
            &borderColor,
            sizeof(borderColor));
    }
}

namespace MeowTV::Views
{
    void PlaybackPresenter::CaptureHostMonitor()
    {
        const ImGuiPlatformMonitor* monitor =
            FindNearestMonitor(ImGui::GetWindowPos(), ImGui::GetWindowSize());

        if (!monitor)
            return;

        m_MonitorPos = monitor->MainPos;
        m_MonitorSize = monitor->MainSize;
        m_WorkPos = monitor->WorkPos;
        m_WorkSize = monitor->WorkSize;
        m_HasMonitor = m_MonitorSize.x > 1.0f && m_MonitorSize.y > 1.0f;
    }

    bool PlaybackPresenter::DrawFullscreen(const DrawSurface& drawSurface)
    {
        ImVec2 monitorPos{};
        ImVec2 monitorSize{};

        if (m_HasMonitor)
        {
            monitorPos = m_MonitorPos;
            // With Per-Monitor V2 awareness, monitor bounds and native
            // viewport sizes use the same physical-pixel coordinate space.
            monitorSize = m_MonitorSize;
        }
        else if (ImGuiViewport* mainViewport = ImGui::GetMainViewport())
        {
            monitorPos = mainViewport->Pos;
            monitorSize = mainViewport->Size;
        }
        else
        {
            return false;
        }

        ImGuiWindowClass windowClass = TemporaryPlayerWindowClass(FullscreenWindowClassId, false);
        ImGui::SetNextWindowClass(&windowClass);
        ImGui::SetNextWindowPos(monitorPos, ImGuiCond_Always);
        ImGui::SetNextWindowSize(monitorSize, ImGuiCond_Always);

        constexpr ImGuiWindowFlags flags =
            ImGuiWindowFlags_NoDecoration |
            ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_NoDocking |
            ImGuiWindowFlags_NoScrollbar |
            ImGuiWindowFlags_NoScrollWithMouse |
            ImGuiWindowFlags_NoNavInputs;

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.0f, 0.0f, 0.0f, 1.0f));

        bool exitRequested = false;

        if (ImGui::Begin("##MeowTVFrontendFullscreenPlayback", nullptr, flags))
        {
            exitRequested = ImGui::IsKeyPressed(ImGuiKey_Escape);

            if (drawSurface)
            {
                drawSurface(ImGui::GetContentRegionAvail(), PlaybackPresentation::Fullscreen);
            }
        }
        ImGui::End();

        ImGui::PopStyleColor();
        ImGui::PopStyleVar(3);

        return exitRequested;
    }

    void PlaybackPresenter::DrawPictureInPicture(
        const DrawSurface& drawSurface)
    {
        ImVec2 workPos{};
        ImVec2 workSize{};

        if (m_HasMonitor)
        {
            workPos = m_WorkPos;
            workSize = m_WorkSize;
        }
        else if (ImGuiViewport* mainViewport = ImGui::GetMainViewport())
        {
            workPos = mainViewport->WorkPos;
            workSize = mainViewport->WorkSize;
        }
        else
        {
            return;
        }

        const float width = std::clamp(workSize.x * 0.30f, 360.0f, 640.0f);
        const ImVec2 defaultSize(width, std::max(202.0f, width * 9.0f / 16.0f));
        constexpr float margin = 24.0f;
        const ImVec2 defaultPos(
            workPos.x + workSize.x - defaultSize.x - margin,
            workPos.y + workSize.y - defaultSize.y - margin);

        ImGuiWindowClass windowClass =
            TemporaryPlayerWindowClass(PictureInPictureWindowClassId, true);
        ImGui::SetNextWindowClass(&windowClass);
        ImGui::SetNextWindowPos(defaultPos, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(defaultSize, ImGuiCond_FirstUseEver);

        constexpr ImGuiWindowFlags flags =
            ImGuiWindowFlags_NoTitleBar |
            ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoDocking |
            ImGuiWindowFlags_NoScrollbar |
            ImGuiWindowFlags_NoScrollWithMouse |
            ImGuiWindowFlags_NoNavInputs;

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.0f, 0.0f, 0.0f, 1.0f));

        if (ImGui::Begin("##MeowTVFrontendPictureInPicturePlayback", nullptr, flags))
        {
            const ImVec2 windowPos = ImGui::GetWindowPos();
            const ImVec2 windowSize = ImGui::GetWindowSize();
            const float maxX = std::max(workPos.x, workPos.x + workSize.x - windowSize.x);
            const float maxY = std::max(workPos.y, workPos.y + workSize.y - windowSize.y);
            const ImVec2 visiblePos(
                std::clamp(windowPos.x, workPos.x, maxX),
                std::clamp(windowPos.y, workPos.y, maxY));

            if (visiblePos.x != windowPos.x || visiblePos.y != windowPos.y)
                ImGui::SetWindowPos(visiblePos, ImGuiCond_Always);

            ApplyRoundedBorderlessPictureInPictureWindow(
                ImGui::GetWindowViewport());

            if (drawSurface)
            {
                drawSurface(ImGui::GetContentRegionAvail(), PlaybackPresentation::PictureInPicture);
            }
        }
        ImGui::End();

        ImGui::PopStyleColor();
        ImGui::PopStyleVar(2);
    }
}
