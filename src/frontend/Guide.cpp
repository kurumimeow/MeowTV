#include "Guide.hpp"
#include "UI.hpp"
#include "../app/Application.hpp"
#include "../browser/BrowserModel.hpp"
#include "../browser/BrowserNode.hpp"
#include "../epg/EPGProgram.hpp"
#include "../guide/GuideModel.hpp"
#include "../media/Media.hpp"
#include "../workspace/Workspace.hpp"
#include <imgui.h>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <memory>
#include <ctime>
#include <string>
#include <string_view>
#include <utility>

namespace MeowTV::Views
{
    namespace
    {
        float RowHeight()
        {
            return UI::Scale(38.0f);
        }

        float RowSpacing()
        {
            return UI::Scale(5.0f);
        }

        float ItemHeight()
        {
            return RowHeight() + RowSpacing();
        }

        float ChannelWidth()
        {
            return UI::Scale(220.0f);
        }

        constexpr float DefaultTimelineMinutes = 360.0f;

        float PixelsPerMinute()
        {
            return UI::Scale(4.5f);
        }

        float HeaderHeight()
        {
            return UI::Scale(44.0f);
        }
        constexpr std::int64_t ProgramIntervalSeconds = 30 * 60;

        std::string FormatTime(std::int64_t timestamp)
        {
            if (timestamp <= 0)
                return {};

            const auto time = static_cast<std::time_t>(timestamp);

            std::tm local{};

#if defined(_WIN32)
            if (localtime_s(&local, &time) != 0)
                return {};
#else
            if (localtime_r(&time, &local) == nullptr)
                return {};
#endif

            char buffer[16]{};

            if (std::strftime(buffer, sizeof(buffer), "%H:%M", &local) == 0)
            {
                return {};
            }

            return buffer;
        }

        std::string FormatDate(std::int64_t timestamp)
        {
            if (timestamp <= 0)
                return {};

            const auto time = static_cast<std::time_t>(timestamp);

            std::tm local{};

#if defined(_WIN32)
            if (localtime_s(&local, &time) != 0)
                return {};
#else
            if (localtime_r(&time, &local) == nullptr)
                return {};
#endif

            char buffer[64]{};
            if (std::strftime(buffer, sizeof(buffer), "%A, %B", &local) == 0)
            {
                return {};
            }

            return std::string(buffer) + " " + std::to_string(local.tm_mday);
        }

        std::string EllipsizeText(std::string_view text, float maxWidth)
        {
            if (text.empty() || maxWidth <= 0.0f)
                return {};

            if (ImGui::CalcTextSize(
                    text.data(),
                    text.data() + text.size()).x <= maxWidth)
            {
                return std::string(text);
            }

            constexpr std::string_view ellipsis = "...";
            const float ellipsisWidth =
                ImGui::CalcTextSize(
                    ellipsis.data(),
                    ellipsis.data() + ellipsis.size()).x;

            if (ellipsisWidth > maxWidth)
                return {};

            std::size_t end = text.size();
            while (end > 0)
            {
                --end;

                // Do not cut a UTF-8 character in the middle.
                while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80)
                {
                    --end;
                }

                std::string result(text.substr(0, end));
                result.append(ellipsis);

                if (ImGui::CalcTextSize(result.c_str()).x <= maxWidth)
                    return result;
            }

            return std::string(ellipsis);
        }

        std::int64_t FloorToInterval(std::int64_t timestamp, std::int64_t interval)
        {
            if (interval <= 0)
                return timestamp;

            return timestamp - timestamp % interval;
        }

        std::int64_t CeilToInterval(std::int64_t timestamp, std::int64_t interval)
        {
            const auto floor = FloorToInterval(timestamp, interval);
            return floor == timestamp ? timestamp : floor + interval;
        }

        // std::string ChannelBadgeText(
        //     std::string_view name)
        // {
        //     if (name.empty())
        //         return "?";

        //     std::string badge;
        //     badge.reserve(2);

        //     bool takeNext = true;

        //     for (const char character : name)
        //     {
        //         if (character == ' ' ||
        //             character == '-' ||
        //             character == '_' ||
        //             character == '\t')
        //         {
        //             takeNext = true;
        //             continue;
        //         }

        //         if (takeNext)
        //         {
        //             badge.push_back(character);
        //             takeNext = false;

        //             if (badge.size() == 2)
        //                 break;
        //         }
        //     }

        //     if (badge.empty())
        //         badge.push_back(name.front());

        //     return badge;
        // }

        std::int64_t TimelineStart(std::int64_t now)
        {
            // Used only as a fallback when no valid EPG timestamps are known.
            return FloorToInterval(now, ProgramIntervalSeconds) - 2 * 60 * 60;
        }

        float TimelineWidth(std::int64_t start, std::int64_t end)
        {
            const auto durationSeconds = std::max<std::int64_t>(1, end - start);

            return static_cast<float>(durationSeconds) / 60.0f * PixelsPerMinute();
        }

        void DrawTimelineHeader(std::int64_t startTimestamp, std::int64_t endTimestamp, float timelineWidth)
        {
            const ImVec2 min = ImGui::GetCursorScreenPos();

            ImDrawList* drawList = ImGui::GetWindowDrawList();

            const ImU32 tickColor = ImGui::GetColorU32(ImGuiCol_Border);
            const ImU32 hourColor = ImGui::GetColorU32(ImGuiCol_TextDisabled);

            for (std::int64_t timestamp = CeilToInterval(startTimestamp, ProgramIntervalSeconds);
                 timestamp <= endTimestamp;
                 timestamp += ProgramIntervalSeconds)
            {
                const auto elapsedMinutes = static_cast<float>(timestamp - startTimestamp) / 60.0f;

                const float x = min.x + elapsedMinutes * PixelsPerMinute();

                const std::string label = FormatTime(timestamp);

                // Use local clock time rather than Unix modulo so hour
                // labels remain correct in half-hour-offset time zones.
                const bool hour =
                    label.size() == 5 &&
                    label[3] == '0' &&
                    label[4] == '0';

                drawList->AddLine(
                    ImVec2(x, min.y + HeaderHeight() - UI::Scale(12.0f)),
                    ImVec2(x, min.y + HeaderHeight()),
                    tickColor,
                    UI::Scale(hour ? 1.5f : 1.0f));

                if (hour)
                {
                    const float labelY = min.y + (HeaderHeight() - ImGui::GetTextLineHeight()) * 0.5f;
                    drawList->AddText(
                        ImVec2(
                            std::max(min.x + UI::Scale(2.0f), x - UI::Scale(18.0f)),
                            labelY),
                        hourColor,
                        label.c_str());
                }
            }

            ImGui::Dummy(ImVec2(timelineWidth, HeaderHeight()));
        }
    }

    float Guide::ChannelLayout::Height() const
    {
        return static_cast<float>(LaneCount) * ItemHeight();
    }

    Guide::ChannelLayout Guide::BuildChannelLayout(
        const std::vector<std::shared_ptr<EPGProgram>>* programs,
        std::int64_t timelineStart,
        std::int64_t timelineEnd) const
    {
        ChannelLayout layout;

        if (!programs)
            return layout;

        // GuideModel exposes programs in start/stop order. Assign lanes
        // directly from that list to avoid creating a temporary visible list.
        std::vector<std::int64_t> laneEnds;

        for (const auto& program : *programs)
        {
            if (!program ||
                program->StopTimestamp <= timelineStart ||
                program->StartTimestamp >= timelineEnd ||
                program->StopTimestamp <= program->StartTimestamp)
            {
                continue;
            }

            int lane = -1;

            for (std::size_t i = 0; i < laneEnds.size(); ++i)
            {
                if (program->StartTimestamp >= laneEnds[i])
                {
                    lane = static_cast<int>(i);
                    laneEnds[i] = program->StopTimestamp;
                    break;
                }
            }

            if (lane < 0)
            {
                lane = static_cast<int>(laneEnds.size());
                laneEnds.push_back(program->StopTimestamp);
            }

            layout.Programs.push_back({ program, lane });
        }

        layout.LaneCount =
            std::max(1, static_cast<int>(laneEnds.size()));

        return layout;
    }

    Guide::Guide(Application& app) :
        m_App(app)
    {
        // The GuideModel owns the program data. When that data changes, it notifies
        // the Guide to invalidate or update only the affected cached layout.
        // The task never calls into the view directly.
        m_App.GetWorkspace().Guide().SetEPGChangeCallback(
            [this](const Media* media)
            {
                OnEPGModelChanged(media);
            });
    }

    Guide::~Guide()
    {
        m_App.GetWorkspace().Guide().SetEPGChangeCallback({});
    }

    void Guide::BeginCacheBuild(
        std::size_t rowCount,
        std::int64_t timelineStart,
        std::int64_t timelineEnd)
    {
        m_CachedChannels.clear();
        m_CachedChannels.reserve(rowCount);
        m_CachedSlotCount = 0;
        m_CacheBuildRowIndex = 0;
        m_CachedSourceRowCount = rowCount;
        m_CachedTimelineStart = timelineStart;
        m_CachedTimelineEnd = timelineEnd;
        m_CacheBuildStarted = true;
    }

    void Guide::BuildCacheChunk(
        const std::vector<BrowserTree::VisibleRow>& rows,
        const GuideModel& guide)
    {
        // Keep the first-open cache work bounded per frame. Large playlists
        // can have many channels and thousands of programmes; building every
        // channel's complete layout at once stalls the render/video thread.
        constexpr std::size_t MaxRowsPerFrame = 32;
        const std::size_t end = std::min(
            rows.size(),
            m_CacheBuildRowIndex + MaxRowsPerFrame);

        for (; m_CacheBuildRowIndex < end; ++m_CacheBuildRowIndex)
        {
            const auto& row = rows[m_CacheBuildRowIndex];
            CachedChannel cached;
            cached.Row = row;

            if (row.Node && row.Node->Item &&
                row.Node->Item->ItemType() == LibraryItemType::Media)
            {
                const auto& media =
                    *static_cast<const Media*>(row.Node->Item.get());
                if (media.Type != MediaType::Live)
                    continue;

                cached.Layout = BuildChannelLayout(
                    guide.GetPrograms(media),
                    m_CachedTimelineStart,
                    m_CachedTimelineEnd);
            }

            cached.SlotStart = m_CachedSlotCount;
            cached.SlotCount = cached.Layout.LaneCount;
            m_CachedSlotCount += cached.SlotCount;
            m_CachedChannels.push_back(std::move(cached));
        }

        if (m_CacheBuildRowIndex >= rows.size())
            m_CacheBuildStarted = false;
    }

    int Guide::FindChannelForSlot(int slot) const
    {
        if (m_CachedChannels.empty())
            return -1;

        int low = 0;
        int high = static_cast<int>(m_CachedChannels.size()) - 1;
        int result = 0;

        while (low <= high)
        {
            const int middle = low + (high - low) / 2;

            if (m_CachedChannels[static_cast<std::size_t>(middle)].SlotStart <= slot)
            {
                result = middle;
                low = middle + 1;
            }
            else
            {
                high = middle - 1;
            }
        }

        return result;
    }

    void Guide::OnEPGModelChanged(const Media* changedMedia)
    {
        // A null media means the entire EPG changed (reset/replacement), or the
        // updated channel is not present in the Guide's current snapshot.
        if (!changedMedia)
        {
            m_TimelineStart = 0;
            m_TimelineEnd = 0;
            m_TimelineHasPrograms = false;
            m_InitialLiveFocusPending = true;
            m_CachedTimelineStart = 0;
            m_CachedTimelineEnd = 0;
            m_CachedChannels.clear();
            m_CachedSlotCount = 0;
            m_CacheBuildRowIndex = 0;
            m_CachedSourceRowCount = 0;
            m_CacheBuildStarted = false;
            return;
        }

        const auto& guide = m_App.GetWorkspace().Guide();
        const auto* programs = guide.GetPrograms(*changedMedia);
        if (!programs)
            return;

        // Inspect only the changed channel. Extended EPG can expand the range,
        // but that does not require discarding every other channel's layout:
        // the previous model-wide bounds already covered all previously loaded
        // programmes. Only this channel can have newly visible programmes.
        std::int64_t channelStart = 0;
        std::int64_t channelEnd = 0;
        for (const auto& program : *programs)
        {
            if (!program || program->StartTimestamp <= 0 ||
                program->StopTimestamp <= program->StartTimestamp)
            {
                continue;
            }

            if (channelStart == 0 || program->StartTimestamp < channelStart)
                channelStart = program->StartTimestamp;
            if (program->StopTimestamp > channelEnd)
                channelEnd = program->StopTimestamp;
        }

        if (channelStart == 0 || channelEnd <= channelStart)
            return;

        if (m_TimelineStart == 0 || m_TimelineEnd <= m_TimelineStart)
            return;

        // Preserve the dynamic timeline bounds, including the first usable
        // EPG arriving when the original guide had no valid programme times.
        if (!m_TimelineHasPrograms)
        {
            m_TimelineStart = channelStart;
            m_TimelineEnd = channelEnd;
            m_TimelineHasPrograms = true;
        }
        else
        {
            if (channelStart < m_TimelineStart)
                m_TimelineStart = channelStart;
            if (channelEnd > m_TimelineEnd)
                m_TimelineEnd = channelEnd;
        }

        const auto timelineStart = m_TimelineStart;
        const auto timelineEnd = m_TimelineEnd;
        bool channelCached = false;

        // Refresh only the affected channel. Cached layouts for all other
        // channels remain valid when the range expands because their programs
        // were already inside the old model-wide time bounds.
        for (std::size_t i = 0; i < m_CachedChannels.size(); ++i)
        {
            auto& channel = m_CachedChannels[i];
            if (!channel.Row.Node || !channel.Row.Node->Item ||
                channel.Row.Node->Item->ItemType() != LibraryItemType::Media)
            {
                continue;
            }

            const auto* media =
                static_cast<const Media*>(channel.Row.Node->Item.get());
            if (media->Type != MediaType::Live || media != changedMedia)
                continue;

            const int oldSlotCount = channel.SlotCount;
            channel.Layout = BuildChannelLayout(
                programs,
                timelineStart,
                timelineEnd);
            channel.SlotCount = channel.Layout.LaneCount;
            channelCached = true;

            const int delta = channel.SlotCount - oldSlotCount;
            if (delta != 0)
            {
                // Row positions after this channel depend on its virtual height.
                for (std::size_t next = i + 1;
                     next < m_CachedChannels.size();
                     ++next)
                {
                    m_CachedChannels[next].SlotStart += delta;
                }
                m_CachedSlotCount += delta;
            }
            break;
        }

        if (channelCached || m_CacheBuildStarted)
        {
            // Keep DrawGrid from clearing/restarting the cache just because
            // this channel extended the timeline. If a chunked build is in
            // progress, rows not built yet will use these updated bounds.
            m_CachedTimelineStart = timelineStart;
            m_CachedTimelineEnd = timelineEnd;
        }
        else if (m_CachedChannels.empty() ||
                 m_CachedTimelineStart == 0 || m_CachedTimelineEnd == 0)
        {
            // No usable cache exists yet; leave the bounds invalid so DrawGrid
            // starts a normal cache build with the latest timeline range.
            m_CachedTimelineStart = 0;
            m_CachedTimelineEnd = 0;
        }
    }

    void Guide::Draw()
    {
        constexpr ImGuiWindowFlags flags =
            ImGuiWindowFlags_NoScrollbar |
            ImGuiWindowFlags_NoScrollWithMouse;

        if (!ImGui::Begin("Guide", nullptr, flags))
        {
            ImGui::End();
            return;
        }

        auto& workspace = m_App.GetWorkspace();
        auto& guide = workspace.Guide();

        const bool focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);

        if (focused)
        {
            workspace.SetActiveContentView(ActiveContentView::Guide);
        }

        if (ImGui::Button("Refresh EPG"))
            m_App.Commands().LoadEPGAsync();

        ImGui::SameLine();
        if (ImGui::Button("Live"))
            m_FocusLiveRequested = true;

        ImGui::SameLine();
        if (ImGui::Button("Now Playing"))
            m_FocusNowPlayingRequested = true;

        ImGui::Separator();

        const auto& rows = guide.Tree().VisibleRows();

        if (!guide.HasEPG())
        {
            ImGui::TextUnformatted("Activate profile to get EPG.");
            ImGui::End();
            return;
        }

        const auto now =
            std::chrono::duration_cast<
                std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();

        DrawGrid(rows, now);
        HandleKeyboard(focused);

        ImGui::End();
    }

    void Guide::DrawGrid(const std::vector<BrowserTree::VisibleRow>& rows, std::int64_t now)
    {
        auto& guide = m_App.GetWorkspace().Guide();
        auto& model = guide.Browser();
        if (m_TimelineStart == 0 || m_TimelineEnd <= m_TimelineStart)
        {
            // EPGModel maintains these bounds as programs are ingested and
            // merged, so opening Guide does not scan every channel's EPG on
            // the render thread just to discover the timeline range.
            m_TimelineHasPrograms =
                guide.GetTimeBounds(m_TimelineStart, m_TimelineEnd);

            if (!m_TimelineHasPrograms)
            {
                m_TimelineStart = TimelineStart(now);
                m_TimelineEnd = m_TimelineStart + static_cast<std::int64_t>(
                    DefaultTimelineMinutes * 60.0f);
            }
        }

        // Focus the current time once the first usable EPG timeline becomes
        // available after an EPG reset/replacement. Channel clicks and later
        // extended-EPG updates do not request focus on their own.
        if (m_InitialLiveFocusPending && m_TimelineHasPrograms)
        {
            m_FocusLiveRequested = true;
            m_InitialLiveFocusPending = false;
        }

        // When no channel has any valid programme timestamps, the timeline is
        // a fallback window around the clock time at the last reset. Recompute
        // that fallback only when the Live button is pressed, so the current
        // clock can be brought into focus without adding a scan to the render loop.
        if (m_FocusLiveRequested && !m_TimelineHasPrograms)
        {
            const auto currentStart = TimelineStart(now);
            const auto currentEnd = currentStart + static_cast<std::int64_t>(
                DefaultTimelineMinutes * 60.0f);

            m_TimelineStart = currentStart;
            m_TimelineEnd = currentEnd;
        }

        const std::int64_t timelineStart = m_TimelineStart;
        const std::int64_t timelineEnd = m_TimelineEnd;
        const float timelineWidth = TimelineWidth(timelineStart, timelineEnd);
        const ImVec2 tableAvailable = ImGui::GetContentRegionAvail();
        const float tableAvailableWidth = tableAvailable.x;
        const float tableAvailableHeight = tableAvailable.y;

        // The clipper virtualizes rows using ItemHeight()-sized lane slots.
        // Table cell Y padding would add extra pixels to every physical row,
        // causing the table's real scroll height to diverge from the clipper's
        // estimated height. That mismatch can make channels near the bottom
        // unreachable. Keep row geometry exact and apply spacing in the row
        // visuals themselves instead.
        const ImVec2 cellPadding = ImGui::GetStyle().CellPadding;
        ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(cellPadding.x, 0.0f));

        if (!ImGui::BeginTable(
                "##GuideTimeline",
                2,
                ImGuiTableFlags_ScrollX |
                ImGuiTableFlags_ScrollY |
                ImGuiTableFlags_Resizable |
                ImGuiTableFlags_SizingFixedFit |
                ImGuiTableFlags_NoPadOuterX |
                ImGuiTableFlags_BordersInnerV |
                ImGuiTableFlags_RowBg))
        {
            ImGui::PopStyleVar();
            return;
        }

        ImGui::TableSetupColumn(
            "Channel",
            ImGuiTableColumnFlags_WidthFixed,
            ChannelWidth());

        ImGui::TableSetupColumn(
            "Programs",
            ImGuiTableColumnFlags_WidthFixed |
                ImGuiTableColumnFlags_NoResize,
            timelineWidth);

        ImGui::TableSetupScrollFreeze(1, 1);

        if (m_FocusLiveRequested)
        {
            // The channel column is frozen; horizontal scrolling should put
            // the current time near the centre of the remaining timeline area.
            // Dear ImGui does not expose a public TableGetColumnWidth() API.
            // Use the configured default width for the focus calculation.
            // The table column remains user-resizable; this only affects the
            // one-time horizontal focus position after the Live button is pressed.
            const float channelColumnWidth = ChannelWidth();
            const float timelineViewportWidth = std::max(
                1.0f,
                tableAvailableWidth - channelColumnWidth - ImGui::GetStyle().ScrollbarSize);
            const std::int64_t focusTimestamp = std::clamp(
                now,
                timelineStart,
                timelineEnd);
            const float currentTimeX =
                static_cast<float>(focusTimestamp - timelineStart) / 60.0f * PixelsPerMinute();
            const float targetScrollX = std::max(
                0.0f,
                currentTimeX - timelineViewportWidth * 0.5f);

            ImGui::SetScrollX(targetScrollX);
            m_FocusLiveRequested = false;
        }

        ImGui::TableNextRow(ImGuiTableRowFlags_Headers, HeaderHeight());

        // The frozen channel header displays the date at the left edge of the
        // currently visible timeline. Reading the table's horizontal scroll
        // every frame keeps the date in sync as the user scrolls left or right.
        const float horizontalScroll = std::max(0.0f, ImGui::GetScrollX());
        const auto visibleStart = timelineStart + static_cast<std::int64_t>(
            horizontalScroll / PixelsPerMinute() * 60.0f);
        const std::string date = FormatDate(visibleStart);

        ImGui::TableSetColumnIndex(0);
        const ImVec2 datePosition = ImGui::GetCursorScreenPos();
        const ImVec2 dateSize = ImGui::CalcTextSize(date.c_str());
        // Dear ImGui does not expose TableGetColumnWidth() in this version.
        // The active column's clip rectangle gives its actual right edge,
        // including when the user resizes the frozen channel column.
        const ImVec2 columnClipMax = ImGui::GetWindowDrawList()->GetClipRectMax();
        const float dateContentWidth = std::max(
            0.0f,
            columnClipMax.x - datePosition.x - ImGui::GetStyle().CellPadding.x);
        ImGui::SetCursorScreenPos(ImVec2(
            datePosition.x + std::max(0.0f, (dateContentWidth - dateSize.x) * 0.5f),
            datePosition.y + (HeaderHeight() - ImGui::GetTextLineHeight()) * 0.5f));
        ImGui::TextUnformatted(date.empty() ? "" : date.c_str());

        ImGui::TableSetColumnIndex(1);
        DrawTimelineHeader(
            timelineStart,
            timelineEnd,
            timelineWidth);

        const bool timelineChanged =
            m_CachedTimelineStart != timelineStart ||
            m_CachedTimelineEnd != timelineEnd;
        const bool sourceRowsChanged = m_CachedSourceRowCount != rows.size();

        if (timelineChanged || sourceRowsChanged ||
            (!m_CacheBuildStarted && m_CachedSourceRowCount == 0))
        {
            BeginCacheBuild(rows.size(), timelineStart, timelineEnd);
        }

        if (m_CacheBuildStarted)
            BuildCacheChunk(rows, guide);

        // Keep the channel focus request pending while the chunked cache is
        // still being built. Once the playing channel is cached, scroll it into
        // view without changing the horizontal timeline position.
        if (m_FocusNowPlayingRequested)
        {
            const auto current = m_App.Playback().Current();
            if (!current || current->Type != MediaType::Live)
            {
                m_FocusNowPlayingRequested = false;
            }
            else
            {
                bool foundPlayingChannel = false;
                for (const auto& channel : m_CachedChannels)
                {
                    if (!channel.Row.Node || !channel.Row.Node->Item ||
                        channel.Row.Node->Item->ItemType() != LibraryItemType::Media)
                    {
                        continue;
                    }

                    const auto* media = static_cast<const Media*>(channel.Row.Node->Item.get());
                    if (media->Type != MediaType::Live || media->Id != current->Id)
                        continue;

                    const float rowTop = static_cast<float>(channel.SlotStart) * ItemHeight();
                    const float rowHeight = channel.Layout.Height();
                    const float viewportHeight = std::max(
                        1.0f,
                        tableAvailableHeight - HeaderHeight() - ImGui::GetStyle().ScrollbarSize);
                    const float targetScrollY = std::max(
                        0.0f,
                        rowTop + rowHeight * 0.5f - viewportHeight * 0.5f);

                    ImGui::SetScrollY(targetScrollY);
                    m_FocusNowPlayingRequested = false;
                    foundPlayingChannel = true;
                    break;
                }

                // If the cache has finished and no matching row exists, the
                // playing channel is not present in the current Guide rows.
                if (!foundPlayingChannel && !m_CacheBuildStarted &&
                    m_CacheBuildRowIndex >= rows.size())
                {
                    m_FocusNowPlayingRequested = false;
                }
            }
        }

        if (m_CachedSlotCount > 0)
        {
            // The clipper sees one fixed-height virtual item per lane.
            // The actual table still receives ONE row per channel, with the
            // row height expanded to fit all of that channel's lanes.
            ImGuiListClipper clipper;
            clipper.Flags = ImGuiListClipperFlags_NoSetTableRowCounters;
            clipper.Begin(m_CachedSlotCount, ItemHeight());

            while (clipper.Step())
            {
                const int firstSlot = clipper.DisplayStart;
                const int lastSlot = clipper.DisplayEnd;

                if (firstSlot >= lastSlot)
                    continue;

                const int firstChannel = FindChannelForSlot(firstSlot);
                const int lastChannel = FindChannelForSlot(lastSlot - 1);

                if (firstChannel < 0 || lastChannel < firstChannel)
                    continue;

                // The display range is expressed in virtual lane slots. A
                // channel may start before the display range or extend past
                // it, so draw the complete channel row whenever it intersects
                // the visible range.
                for (int channelIndex = firstChannel; channelIndex <= lastChannel; ++channelIndex)
                {
                    const auto& channel = m_CachedChannels[static_cast<std::size_t>(channelIndex)];

                    clipper.SeekCursorForItem(channel.SlotStart);

                    DrawChannelRow(
                        channel.Row.Node,
                        channelIndex,
                        timelineStart,
                        timelineEnd,
                        timelineWidth,
                        now,
                        model,
                        channel.Layout);
                }
            }
        }

        ImGui::EndTable();
        ImGui::PopStyleVar();
    }

    void Guide::DrawChannelRow(
        BrowserNode* node,
        int channelIndex,
        std::int64_t timelineStart,
        std::int64_t timelineEnd,
        float timelineWidth,
        std::int64_t now,
        BrowserModel& model,
        const ChannelLayout& layout)
    {
        if (!node || !node->Item ||
            node->Item->ItemType() != LibraryItemType::Media)
        {
            return;
        }

        auto* media = static_cast<Media*>(node->Item.get());
        if (media->Type != MediaType::Live)
            return;

        const float rowHeight = layout.Height();

        ImGui::TableNextRow(ImGuiTableRowFlags_None, rowHeight);

        ImGui::TableSetBgColor(
            ImGuiTableBgTarget_RowBg0,
            ImGui::GetColorU32(
                (channelIndex & 1)
                    ? ImGuiCol_TableRowBgAlt
                    : ImGuiCol_TableRowBg));

        ImGui::TableSetColumnIndex(0);

        const Media* current = m_App.Playback().Current().get();

        const bool playing = current && current->Id == media->Id;

        // The table row occupies LaneCount * ItemHeight() pixels for the
        // clipper. Leave RowSpacing() at the bottom of the channel card so the
        // visible card-to-card gap is explicit rather than added by table
        // cell padding.
        const float channelCardHeight = std::max(1.0f, rowHeight - RowSpacing());

        ImVec2 channelCardPosition = ImGui::GetCursorScreenPos();
        channelCardPosition.y += RowSpacing() * 0.5f;
        ImGui::SetCursorScreenPos(channelCardPosition);

        const bool clicked = UI::SelectableRow(
            node,
            media->Name,
            model.IsSelected(node),
            channelCardHeight / UI::Scale(1.0f),
            14.0f, // 58.0f,
            8.0f,
            playing);

        const bool doubleClicked =
            ImGui::IsItemHovered() &&
            ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);

        if (clicked)
        {
            model.Select(node);
            m_App.LoadGuideChannelExtendedEPGAsync();
        }

        if (doubleClicked)
        {
            model.Select(node);
            m_App.PlayAsync();
        }

        ImDrawList* drawList = ImGui::GetWindowDrawList();

        // const ImVec2 rowMin = ImGui::GetItemRectMin();

        // constexpr float BadgeSize = 28.0f;

        // const ImVec2 badgeMin(
        //     rowMin.x + 10.0f,
        //     rowMin.y + (channelCardHeight - BadgeSize) * 0.5f);
        // const ImVec2 badgeMax(
        //     badgeMin.x + BadgeSize,
        //     badgeMin.y + BadgeSize);

        // drawList->AddRectFilled(
        //     badgeMin,
        //     badgeMax,
        //     ImGui::GetColorU32(
        //         model.IsSelected(node)
        //             ? ImGuiCol_ButtonActive
        //             : ImGuiCol_FrameBg),
        //     BadgeSize * 0.5f);

        // const std::string badge = ChannelBadgeText(media->Name);

        // const ImVec2 badgeTextSize = ImGui::CalcTextSize(badge.c_str());

        // drawList->AddText(
        //     ImVec2(
        //         badgeMin.x + (BadgeSize - badgeTextSize.x) * 0.5f,
        //         badgeMin.y + (BadgeSize - badgeTextSize.y) * 0.5f),
        //     ImGui::GetColorU32(ImGuiCol_Text),
        //     badge.c_str());

        ImGui::TableSetColumnIndex(1);

        const ImVec2 timelineMin = ImGui::GetCursorScreenPos();

        const float pixelsPerSecond = PixelsPerMinute() / 60.0f;

        ImGui::Dummy(ImVec2(timelineWidth, rowHeight));

        const ImVec2 timelineMax(timelineMin.x + timelineWidth, timelineMin.y + rowHeight);

        ImGui::PushClipRect(timelineMin, timelineMax, true);

        const ImVec2 mouse = ImGui::GetMousePos();

        // Program rectangles can extend beyond the visible table column when
        // the timeline is horizontally scrolled. The draw list clips those
        // rectangles, but manual mouse hit-testing does not. Restrict hover and
        // clicks to both the Guide window and the actually visible timeline clip
        // so a click in a neighbouring pane cannot activate an off-screen EPG.
        const ImVec2 clipMin = drawList->GetClipRectMin();
        const ImVec2 clipMax = drawList->GetClipRectMax();
        const bool mouseInTimeline =
            ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows) &&
            mouse.x >= clipMin.x && mouse.x < clipMax.x &&
            mouse.y >= clipMin.y && mouse.y < clipMax.y;

        int hoveredProgram = -1;

        for (std::size_t programIndex = 0; programIndex < layout.Programs.size(); ++programIndex)
        {
            const auto& lane = layout.Programs[programIndex];
            const auto& program = lane.Program;

            if (!program)
                continue;

            const std::int64_t visibleStart =
                program->StartTimestamp > timelineStart
                    ? program->StartTimestamp
                    : timelineStart;

            const std::int64_t visibleStop =
                program->StopTimestamp < timelineEnd
                    ? program->StopTimestamp
                    : timelineEnd;

            if (visibleStop <= visibleStart)
                continue;

            const float x =
                static_cast<float>(visibleStart - timelineStart) * pixelsPerSecond;

            const float width =
                static_cast<float>(visibleStop - visibleStart) * pixelsPerSecond;

            if (width < UI::Scale(2.0f))
                continue;

            const float top =
                timelineMin.y +
                RowSpacing() * 0.5f +
                static_cast<float>(lane.Lane) * ItemHeight();

            const ImVec2 rectMin(timelineMin.x + x, top);
            const ImVec2 rectMax(
                rectMin.x + width,
                rectMin.y + RowHeight());

            const bool programHovered =
                mouseInTimeline &&
                mouse.x >= rectMin.x &&
                mouse.x <= rectMax.x &&
                mouse.y >= rectMin.y &&
                mouse.y <= rectMax.y;

            if (programHovered)
                hoveredProgram = static_cast<int>(programIndex);

            const bool currentProgram =
                program->StartTimestamp <= now &&
                now < program->StopTimestamp;

            const ImU32 background =
                ImGui::GetColorU32(
                    currentProgram
                        ? (programHovered ? ImGuiCol_ButtonActive : ImGuiCol_Button)
                        : (programHovered ? ImGuiCol_HeaderHovered : ImGuiCol_FrameBg));

            drawList->AddRectFilled(
                rectMin,
                rectMax,
                background,
                UI::Scale(8.0f));

            drawList->AddRect(
                rectMin,
                rectMax,
                ImGui::GetColorU32(ImGuiCol_Border),
                UI::Scale(8.0f),
                ImDrawFlags_None,
                UI::Scale(1.0f));

            const std::string_view title =
                program->Name.empty() ? std::string_view("Untitled") : std::string_view(program->Name);

            const float textPadding = UI::Scale(8.0f);
            const float textMaxWidth = rectMax.x - rectMin.x - textPadding * 2.0f;
            const std::string displayTitle = EllipsizeText(title, textMaxWidth);

            if (!displayTitle.empty())
            {
                const float textY = rectMin.y + (RowHeight() - ImGui::GetTextLineHeight()) * 0.5f;

                drawList->AddText(
                    ImVec2(rectMin.x + textPadding, textY),
                    ImGui::GetColorU32(ImGuiCol_Text),
                    displayTitle.c_str());
            }
        }

        if (hoveredProgram >= 0 && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        {
            model.Select(node);
            m_App.LoadGuideChannelExtendedEPGAsync();
        }

        if (hoveredProgram >= 0 && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
        {
            model.Select(node);
            m_App.PlayAsync();
        }

        if (now >= timelineStart && now < timelineEnd)
        {
            const float currentX = static_cast<float>(now - timelineStart) * pixelsPerSecond;

            drawList->AddLine(
                ImVec2(
                    timelineMin.x + currentX,
                    timelineMin.y + RowSpacing() * 0.5f),
                ImVec2(
                    timelineMin.x + currentX,
                    timelineMin.y + rowHeight - RowSpacing() * 0.5f),
                ImGui::GetColorU32(ImGuiCol_NavHighlight),
                UI::Scale(2.0f));
        }

        ImGui::PopClipRect();

        if (hoveredProgram >= 0 && ImGui::IsWindowHovered())
        {
            const auto& program = layout.Programs[static_cast<std::size_t>(hoveredProgram)].Program;

            if (program)
            {
                const std::string title =
                    program->Name.empty()
                        ? "Untitled"
                        : program->Name;
                const std::string startTime = FormatTime(program->StartTimestamp);
                const std::string endTime = FormatTime(program->StopTimestamp);
                std::string timeRange;
                if (!startTime.empty() && !endTime.empty())
                    timeRange = startTime + " - " + endTime;
                else if (!startTime.empty())
                    timeRange = startTime;
                else if (!endTime.empty())
                    timeRange = endTime;

                ImGui::BeginTooltip();
                ImGui::PushTextWrapPos(ImGui::GetFontSize() * 40.0f);
                ImGui::TextUnformatted(title.c_str());
                if (!timeRange.empty())
                {
                    ImGui::SameLine();
                    const float timeWidth = ImGui::CalcTextSize(timeRange.c_str()).x;
                    const float rightAlignedX = ImGui::GetWindowContentRegionMax().x - timeWidth;
                    if (rightAlignedX > ImGui::GetCursorPosX())
                        ImGui::SetCursorPosX(rightAlignedX);
                    ImGui::TextDisabled("%s", timeRange.c_str());
                }

                if (!program->Description.empty())
                {
                    ImGui::Separator();
                    ImGui::TextUnformatted(program->Description.c_str());
                }
                else
                {
                    ImGui::TextDisabled("No description available");
                }

                ImGui::PopTextWrapPos();
                ImGui::EndTooltip();
            }
        }
    }

    void Guide::HandleKeyboard(bool focused)
    {
        if (!focused)
            return;

        auto& model = m_App.GetWorkspace().Guide().Browser();

        const bool selectionChanged =
            ImGui::IsKeyPressed(ImGuiKey_UpArrow) ||
            ImGui::IsKeyPressed(ImGuiKey_DownArrow);

        if (ImGui::IsKeyPressed(ImGuiKey_UpArrow))
            model.SelectPrevious();

        if (ImGui::IsKeyPressed(ImGuiKey_DownArrow))
            model.SelectNext();

        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow))
            model.CollapseSelected();

        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow))
            model.ExpandSelected();

        if (ImGui::IsKeyPressed(ImGuiKey_Backspace))
            model.SelectParent();

        if (selectionChanged)
        {
            auto* node = model.Selected();
            if (node && node->Item && node->Item->ItemType() == LibraryItemType::Media)
            {
                const auto* media = static_cast<const Media*>(node->Item.get());

                if (media->Type == MediaType::Live)
                    m_App.LoadGuideChannelExtendedEPGAsync();
            }
        }

        if (ImGui::IsKeyPressed(ImGuiKey_Enter))
            m_App.PlayAsync();
    }
}
