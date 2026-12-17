#pragma once
#include <functional>
#include <imgui.h>

namespace MeowTV::Views
{
    enum class PlaybackPresentation;

    // Owns only temporary playback platform windows. It remembers the monitor
    // containing the ordinary Playback window, then presents fullscreen/PiP on
    // that monitor without ever docking or undocking the normal window.
    class PlaybackPresenter final
    {
    public:
        using DrawSurface =
            std::function<void(const ImVec2&, PlaybackPresentation)>;

        void CaptureHostMonitor();

        // Returns true when the fullscreen window itself requests an exit.
        bool DrawFullscreen(const DrawSurface& drawSurface);
        void DrawPictureInPicture(const DrawSurface& drawSurface);

    private:
        ImVec2 m_MonitorPos{};
        ImVec2 m_MonitorSize{};
        ImVec2 m_WorkPos{};
        ImVec2 m_WorkSize{};
        bool m_HasMonitor = false;
    };
}
