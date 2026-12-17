#pragma once
#include "Browser.hpp"
#include "Playback.hpp"
#include "Profiles.hpp"
#include "Search.hpp"
#include "Guide.hpp"

namespace MeowTV
{
    class Application;

    // Root of the V2 frontend. Application-level composition lives here;
    // feature-specific behavior remains in Profiles, Browser and Playback.
    class Frontend final
    {
    public:
        explicit Frontend(Application& app);

        void Draw();

        Application& App() noexcept;
        const Application& App() const noexcept;

    private:
        void DrawDockspace();
        void DrawMenuBar();
        void DrawLoadingModal();
        void CaptureDockRatios();
        void EnsureContentViewsDocked();

        Application& m_App;
        Views::Profiles m_Profiles;
        Views::Browser m_Browser;
        Views::Search m_Search;
        Views::Guide m_Guide;
        Views::Playback m_Playback;

        bool m_DockLayoutChecked = false;
        bool m_DockSizingMigrated = false;
        bool m_DockRatiosValid = false;
        bool m_ContentViewDockMigrationChecked = false;

        unsigned int m_DockspaceId = 0;
        float m_LastDockspaceWidth = 0.0f;
        float m_ProfileSplitRatio = 0.21f;
        float m_BrowserSplitRatio = 0.25f / (1.0f - 0.21f);
    };
}
