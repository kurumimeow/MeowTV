#pragma once
#include "../browser/BrowserTree.hpp"
#include <cstdint>
#include <memory>
#include <vector>

namespace MeowTV
{
    class Application;
    class BrowserModel;
    class BrowserNode;
    class GuideModel;
    class EPGProgram;
    class Media;

    namespace Views
    {
        class Guide final
        {
        public:
            explicit Guide(Application& app);
            ~Guide();

            void Draw();

        private:
            struct ProgramLane
            {
                std::shared_ptr<EPGProgram> Program;
                int Lane = 0;
            };

            struct ChannelLayout
            {
                std::vector<ProgramLane> Programs;
                int LaneCount = 1;

                float Height() const;
            };

            // A channel is still ONE table row. SlotStart/SlotCount are only
            // used by the clipper: a channel with N lanes occupies N virtual
            // fixed-height slots.
            struct CachedChannel
            {
                BrowserTree::VisibleRow Row;
                ChannelLayout Layout;
                int SlotStart = 0;
                int SlotCount = 1;
            };

            ChannelLayout BuildChannelLayout(
                const std::vector<std::shared_ptr<EPGProgram>>* programs,
                std::int64_t timelineStart,
                std::int64_t timelineEnd) const;

            void BeginCacheBuild(
                std::size_t rowCount,
                std::int64_t timelineStart,
                std::int64_t timelineEnd);
            void BuildCacheChunk(
                const std::vector<BrowserTree::VisibleRow>& rows,
                const GuideModel& guide);

            int FindChannelForSlot(int slot) const;
            void DrawGrid(
                const std::vector<BrowserTree::VisibleRow>& rows,
                std::int64_t now);

            void DrawChannelRow(
                BrowserNode* node,
                int channelIndex,
                std::int64_t timelineStart,
                std::int64_t timelineEnd,
                float timelineWidth,
                std::int64_t now,
                BrowserModel& model,
                const ChannelLayout& layout);

            void HandleKeyboard(bool focused);
            void OnEPGModelChanged(const Media* media);

            Application& m_App;

            // Current time range covered by the loaded EPG. These values are
            // recalculated only after a full load/reset or when an incremental
            // channel update expands the range.
            std::int64_t m_TimelineStart = 0;
            std::int64_t m_TimelineEnd = 0;
            bool m_TimelineHasPrograms = false;

            // Request one automatic Live focus after the first valid EPG timeline
            // becomes available following an EPG reset/replacement.
            bool m_InitialLiveFocusPending = true;

            // Explicit focus requests from the Guide toolbar buttons.
            bool m_FocusLiveRequested = false;
            bool m_FocusNowPlayingRequested = false;

            // Time range used to build the current cached channel layouts.
            std::int64_t m_CachedTimelineStart = 0;
            std::int64_t m_CachedTimelineEnd = 0;
            std::vector<CachedChannel> m_CachedChannels;
            int m_CachedSlotCount = 0;

            // Build the first Guide layout over several frames instead of
            // processing every channel and EPG programme in one render frame.
            std::size_t m_CacheBuildRowIndex = 0;
            std::size_t m_CachedSourceRowCount = 0;
            bool m_CacheBuildStarted = false;
        };
    }
}
