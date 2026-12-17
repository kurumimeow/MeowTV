#include "PlaybackSubtitles.hpp"
#include "UI.hpp"
#include "../app/Application.hpp"
#include "../player/IPlayer.hpp"
#include "../tasks/SubtitleDownloadTask.hpp"
#include "../tasks/SubtitleSearchTask.hpp"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <imgui.h>
#include <utility>

namespace
{
    void DrawCenteredStatusText(const char* text, bool disabled = true)
    {
        if (!text || *text == '\0')
            return;

        const float availableWidth = ImGui::GetContentRegionAvail().x;
        const ImVec2 textSize = ImGui::CalcTextSize(
            text,
            nullptr,
            false,
            availableWidth);

        const float startX = ImGui::GetCursorPosX();
        const float offsetX = std::max(
            0.0f,
            (availableWidth - textSize.x) * 0.5f);

        ImGui::SetCursorPosX(startX + offsetX);
        ImGui::PushTextWrapPos(startX + availableWidth);
        if (disabled)
        {
            ImGui::PushStyleColor(
                ImGuiCol_Text,
                ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
            ImGui::TextWrapped("%s", text);
            ImGui::PopStyleColor();
        }
        else
        {
            ImGui::TextWrapped("%s", text);
        }
        ImGui::PopTextWrapPos();
    }
}

namespace MeowTV::Views
{
    PlaybackSubtitles::PlaybackSubtitles(Application& app) :
        m_App(app)
    {
    }

    void PlaybackSubtitles::Update()
    {
        const auto path = m_FileDialog.TakeResult();
        if (path)
            m_App.Player().AddSubtitleFile(*path);
    }

    bool PlaybackSubtitles::DrawSelectionPage()
    {
        auto& player = m_App.Player();
        const auto& tracks = player.SubtitleTracks();

        const auto selected = std::find_if(
            tracks.begin(),
            tracks.end(),
            [](const PlayerTrack& track)
            {
                return track.Selected;
            });
        const PlayerTrack* selectedTrack = selected != tracks.end() ? &*selected : nullptr;

        ImGui::PushID("FrontendUploadSubtitle");
        if (UI::MenuRow(
            "Upload subtitle",
            false,
            player.IsReady() && !m_FileDialog.IsOpen(),
            false,
            false))
        {
            m_FileDialog.OpenSubtitle(m_App.GetRenderer().GetWindow());
        }
        ImGui::PopID();

        auto* currentMedia = m_App.Playback().Current().get();

        ImGui::PushID("FrontendSearchOnlineSubtitle");
        const bool openOnlineSearch = UI::MenuRow(
            "Search online",
            false,
            currentMedia != nullptr && player.IsReady(),
            false,
            true);
        ImGui::PopID();

        if (openOnlineSearch)
        {
            const auto context = m_App.Library().BuildContext(*currentMedia);

            OpenOnlineSearch(currentMedia->Id, context.SearchName());
        }

        for (const PlayerTrack& track : tracks)
        {
            if (!track.LocalFile)
                continue;

            ImGui::PushID(static_cast<int>(track.Id));
            if (UI::MenuRow(
                TrackLabel(track),
                track.Selected,
                true,
                false,
                false))
            {
                player.SelectSubtitleTrack(track.Id);
            }
            ImGui::PopID();
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        ImGui::PushID("FrontendSubtitleOff");
        if (UI::MenuRow(
            "Off",
            selectedTrack == nullptr,
            true,
            false,
            false))
        {
            player.SelectSubtitleTrack(-1);
        }
        ImGui::PopID();

        for (const PlayerTrack& track : tracks)
        {
            if (track.LocalFile)
                continue;

            ImGui::PushID(static_cast<int>(track.Id));
            if (UI::MenuRow(
                TrackLabel(track),
                track.Selected,
                true,
                false,
                false))
            {
                player.SelectSubtitleTrack(track.Id);
            }
            ImGui::PopID();
        }

        return openOnlineSearch;
    }

    bool PlaybackSubtitles::DrawOnlineSearchPage()
    {
        const bool busy = m_Searching || m_Downloading;
        const ImGuiStyle& style = ImGui::GetStyle();
        const float searchGap = UI::Scale(6.0f);

        const float searchButtonWidth =
            ImGui::CalcTextSize("Search").x +
            style.FramePadding.x * 2.0f;
        const float queryWidth = std::max(
            1.0f,
            ImGui::GetContentRegionAvail().x - searchGap - searchButtonWidth);

        ImGui::SetNextItemWidth(queryWidth);
        const bool submitted = ImGui::InputText(
            "##FrontendOnlineSubtitleQuery",
            m_Query.data(),
            m_Query.size(),
            ImGuiInputTextFlags_EnterReturnsTrue);

        ImGui::SameLine(0.0f, searchGap);

        if (busy)
            ImGui::BeginDisabled();

        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, UI::Scale(7.0f));
        const bool searchClicked = ImGui::Button(
            "Search",
            ImVec2(searchButtonWidth, 0.0f));
        ImGui::PopStyleVar();

        if (busy)
            ImGui::EndDisabled();

        if ((submitted || searchClicked) && !busy)
            StartSearch();

        if (!m_Error.empty())
        {
            ImGui::Spacing();
            DrawCenteredStatusText(m_Error.c_str(), false);
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        if (m_Searching)
        {
            DrawCenteredStatusText("Searching subtitles");
        }
        else if (m_Results.empty())
        {
            DrawCenteredStatusText("No subtitle results.");
        }
        else
        {
            for (const auto& subtitle : m_Results)
            {
                const bool downloading = m_Downloading && subtitle.Id == m_DownloadingId;

                std::string label = ResultLabel(subtitle);
                if (downloading)
                    label += "  Downloading";

                if (busy)
                    ImGui::BeginDisabled();

                const bool clicked = UI::SelectableRow(
                    &subtitle,
                    label,
                    false);

                if (busy)
                    ImGui::EndDisabled();

                if (clicked && !busy)
                    StartDownload(subtitle);
            }
        }

        if (!m_SubtitleAdded)
            return false;

        m_SubtitleAdded = false;
        return true;
    }

    void PlaybackSubtitles::OpenOnlineSearch(ObjectId mediaId, std::string_view mediaName)
    {
        if (m_Task)
            m_Task->Cancel();

        m_Task.reset();
        m_MediaId = mediaId;
        m_Results.clear();
        m_Error.clear();
        m_Searching = false;
        m_Downloading = false;
        m_SubtitleAdded = false;
        m_DownloadingId.clear();
        m_Query.fill('\0');

        const std::size_t size = std::min(mediaName.size(), m_Query.size() - 1);

        std::memcpy(m_Query.data(), mediaName.data(), size);
    }

    void PlaybackSubtitles::StartSearch()
    {
        const std::string query = TrimmedQuery(m_Query.data());
        if (query.empty())
        {
            m_Error = "Enter a subtitle search query.";
            return;
        }

        m_Error.clear();
        m_Results.clear();
        m_Searching = true;

        auto task = m_App.Tasks().Submit(
            std::make_unique<SubtitleSearchTask>(
                m_Provider,
                query,
                [this](
                    bool success,
                    std::vector<OnlineSubtitleResult> results,
                    std::string error)
                {
                    m_Task.reset();
                    m_Searching = false;

                    if (!success)
                    {
                        m_Error = std::move(error);
                        return;
                    }

                    m_Error.clear();
                    m_Results = std::move(results);
                }));

        if (!task)
        {
            m_Searching = false;
            m_Error = "Unable to start subtitle search.";
            return;
        }

        m_Task = std::move(task);
    }

    void PlaybackSubtitles::StartDownload(const OnlineSubtitleResult& subtitle)
    {
        m_Error.clear();
        m_Downloading = true;
        m_DownloadingId = subtitle.Id;

        auto task = m_App.Tasks().Submit(
            std::make_unique<SubtitleDownloadTask>(
                m_Provider,
                subtitle,
                [this](
                    bool success,
                    std::vector<std::string> paths,
                    std::string error)
                {
                    m_Task.reset();
                    m_Downloading = false;
                    m_DownloadingId.clear();

                    if (!success)
                    {
                        m_Error = std::move(error);
                        return;
                    }

                    auto* current = m_App.Playback().Current().get();
                    if (!current || current->Id != m_MediaId)
                    {
                        m_Error = "Playback changed before the subtitle finished downloading.";
                        return;
                    }

                    const bool select = paths.size() == 1;
                    std::size_t added = 0;

                    for (const std::string& path : paths)
                    {
                        if (m_App.Player().AddSubtitleFile(path, select))
                            ++added;
                    }

                    if (added == 0)
                    {
                        m_Error = "Unable to load the downloaded subtitle.";
                        return;
                    }

                    if (added != paths.size())
                    {
                        m_Error = "Some files in the subtitle package could not be loaded.";
                    }
                    else
                    {
                        m_Error.clear();
                    }

                    m_SubtitleAdded = true;
                }));

        if (!task)
        {
            m_Downloading = false;
            m_DownloadingId.clear();
            m_Error = "Unable to start subtitle download.";
            return;
        }

        m_Task = std::move(task);
    }

    std::string PlaybackSubtitles::TrackLabel(const PlayerTrack& track)
    {
        std::string label;

        if (!track.Language.empty())
            label += track.Language;

        if (!track.Title.empty())
        {
            if (!label.empty())
                label += " - ";
            label += track.Title;
        }

        if (label.empty() && !track.Codec.empty())
            label = track.Codec;

        if (label.empty())
            label = "Track " + std::to_string(track.Id);

        return label;
    }

    std::string PlaybackSubtitles::ResultLabel(const OnlineSubtitleResult& subtitle)
    {
        std::string label;

        if (!subtitle.Language.empty())
        {
            label += '[';
            label += subtitle.Language;
            label += "] ";
        }

        label += subtitle.FileName;
        return label;
    }

    std::string PlaybackSubtitles::TrimmedQuery(const char* text)
    {
        std::string query = text ? text : "";

        const auto first = std::find_if_not(
            query.begin(),
            query.end(),
            [](unsigned char character)
            {
                return std::isspace(character) != 0;
            });

        const auto last = std::find_if_not(
            query.rbegin(),
            query.rend(),
            [](unsigned char character)
            {
                return std::isspace(character) != 0;
            }).base();

        if (first >= last)
            return {};

        return std::string(first, last);
    }
}
