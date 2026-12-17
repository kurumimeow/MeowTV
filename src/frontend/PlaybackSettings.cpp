#include "PlaybackSettings.hpp"
#include "UI.hpp"
#include "../app/Application.hpp"
#include "../player/IPlayer.hpp"
#include <algorithm>
#include <array>
#include <cfloat>
#include <cstdio>
#include <cstdlib>
#include <imgui.h>
#include <string>
#include <utility>

namespace
{
    constexpr const char* PopupId = "FrontendPlaybackSettingsPopup";

    std::string AudioTrackLabel(const MeowTV::PlayerTrack& track)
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

    std::string PlaybackSpeedLabel(double speed)
    {
        if (std::abs(speed - 1.0) < 0.001)
            return "1x (Normal)";

        char label[24]{};
        std::snprintf(label, sizeof(label), "%.3gx", speed);
        return label;
    }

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
    PlaybackSettings::PlaybackSettings(Application& app) :
        m_App(app),
        m_Subtitles(app)
    {
        m_Pages.reserve(10);
        BuildPages();
    }

    void PlaybackSettings::Update()
    {
        m_Subtitles.Update();
    }

    void PlaybackSettings::OpenMain()
    {
        Open(PlaybackSettingsPage::Main);
    }

    void PlaybackSettings::OpenSubtitles()
    {
        Open(PlaybackSettingsPage::Subtitles);
    }

    void PlaybackSettings::Open(PlaybackSettingsPage page)
    {
        if (!FindPage(page))
            return;

        m_CurrentPage = page;
        m_Open = true;
        ImGui::OpenPopup(PopupId);
    }

    bool PlaybackSettings::IsOpen() const
    {
        return m_Open;
    }

    void PlaybackSettings::DrawPopup(float maxHeight)
    {
        const float popupWidth = UI::Scale(280.0f);

        ImGui::SetNextWindowSizeConstraints(
            ImVec2(popupWidth, 0.0f),
            ImVec2(
                popupWidth,
                std::min(UI::Scale(520.0f), maxHeight)));

        const UI::PopupStyle popupStyle;
        if (ImGui::BeginPopup(PopupId, ImGuiWindowFlags_AlwaysAutoResize))
        {
            m_Open = true;
            DrawCurrentPage();
            ImGui::EndPopup();
        }
        else if (!ImGui::IsPopupOpen(PopupId))
        {
            // Keep an explicit state bit because the popup is opened inside
            // PlaybackSurface's presentation-specific ImGui ID scope while
            // keyboard shortcuts are evaluated before that scope is pushed.
            m_Open = false;
        }
    }

    Page& PlaybackSettings::AddPage(
        PlaybackSettingsPage id,
        std::string title,
        std::optional<PlaybackSettingsPage> backPage)
    {
        m_Pages.push_back(PageDefinition{
            id,
            backPage,
            Page(std::move(title))});

        return m_Pages.back().Content;
    }

    PlaybackSettings::PageDefinition*
        PlaybackSettings::FindPage(PlaybackSettingsPage id)
    {
        for (auto& page : m_Pages)
        {
            if (page.Id == id)
                return &page;
        }

        return nullptr;
    }

    void PlaybackSettings::DrawCurrentPage()
    {
        PageDefinition* page = FindPage(m_CurrentPage);
        if (!page)
            return;

        DrawHeader(*page);
        page->Content.Draw();
    }

    void PlaybackSettings::DrawHeader(const PageDefinition& page)
    {
        const std::string& title = page.Content.Title();

        if (!page.BackPage)
        {
            const ImVec2 titleSize = ImGui::CalcTextSize(title.c_str());
            const float availableWidth = ImGui::GetContentRegionAvail().x;
            const float startX = ImGui::GetCursorPosX();

            ImGui::SetCursorPosX(
                startX +
                std::max(
                    0.0f,
                    (availableWidth - titleSize.x) * 0.5f));

            ImGui::TextUnformatted(title.c_str());
            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();
            return;
        }

        const float headerHeight = UI::Scale(22.0f);
        const ImVec2 startScreen = ImGui::GetCursorScreenPos();
        const float startCursorY = ImGui::GetCursorPosY();

        if (UI::BackButton())
            m_CurrentPage = *page.BackPage;

        const ImVec2 titleSize = ImGui::CalcTextSize(title.c_str());
        const float titleX =
            ImGui::GetWindowPos().x +
            (ImGui::GetWindowWidth() - titleSize.x) * 0.5f;
        const float titleY =
            startScreen.y +
            (headerHeight - titleSize.y) * 0.5f - UI::Scale(2.0f);

        ImGui::GetWindowDrawList()->AddText(
            ImVec2(titleX, titleY),
            ImGui::GetColorU32(ImGuiCol_Text),
            title.c_str());

        ImGui::SetCursorPosY(startCursorY + headerHeight);
        ImGui::Separator();
        ImGui::Spacing();
    }

    void PlaybackSettings::BuildPages()
    {
        BuildMainPage();
        BuildQualityPage();
        BuildSubtitlePages();
        BuildAudioPage();
        BuildPlaybackSpeedPage();
        BuildPlaybackPage();
        BuildSubtitleCustomizationPage();
        BuildVideoPages();
    }

    void PlaybackSettings::BuildMainPage()
    {
        auto& main = AddPage(PlaybackSettingsPage::Main, "Settings");

        auto& general = main.Add<Group>();
        general.Add<MenuItem>(
            "Quality",
            [this] { Open(PlaybackSettingsPage::Quality); });
        general.Add<MenuItem>(
            "Subtitles",
            [this] { Open(PlaybackSettingsPage::Subtitles); });
        general.Add<MenuItem>(
            "Audio",
            [this] { Open(PlaybackSettingsPage::Audio); });
        general.Add<MenuItem>(
            "Playback speed",
            [this] { Open(PlaybackSettingsPage::PlaybackSpeed); });

        main.Add<ImGuiItem>([]
        {
            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();
        });

        auto& playback = main.Add<Group>();
        playback.Add<MenuItem>(
            "Playback settings",
            [this] { Open(PlaybackSettingsPage::Playback); });
    }

    void PlaybackSettings::BuildQualityPage()
    {
        auto& quality = AddPage(
            PlaybackSettingsPage::Quality,
            "Quality",
            PlaybackSettingsPage::Main);

        auto& choices = quality.Add<Group>();
        choices.Add<ChoiceItem>(
            "Auto",
            [] { return true; },
            [] {});

        quality.Add<ImGuiItem>([]
        {
            ImGui::Spacing();
            //ImGui::TextDisabled("Uses the quality provided by the stream.");
        });
    }

    void PlaybackSettings::BuildSubtitlePages()
    {
        auto& subtitles = AddPage(
            PlaybackSettingsPage::Subtitles,
            "Subtitles",
            PlaybackSettingsPage::Main);

        subtitles.Add<ImGuiItem>([this]
        {
            if (m_Subtitles.DrawSelectionPage())
                Open(PlaybackSettingsPage::OnlineSubtitles);
        });

        auto& onlineSubtitles = AddPage(
            PlaybackSettingsPage::OnlineSubtitles,
            "Search subtitles",
            PlaybackSettingsPage::Subtitles);

        onlineSubtitles.Add<ImGuiItem>([this]
        {
            if (m_Subtitles.DrawOnlineSearchPage())
                Open(PlaybackSettingsPage::Subtitles);
        });
    }

    void PlaybackSettings::BuildAudioPage()
    {
        auto& audio = AddPage(
            PlaybackSettingsPage::Audio,
            "Audio",
            PlaybackSettingsPage::Main);

        audio.Add<ImGuiItem>([this]
        {
            auto& player = m_App.Player();
            const auto& tracks = player.AudioTracks();

            if (tracks.empty())
            {
                //ImGui::TextDisabled("No alternate audio tracks.");
                DrawCenteredStatusText("No alternate audio tracks.");
                return;
            }

            for (const PlayerTrack& track : tracks)
            {
                ImGui::PushID(static_cast<int>(track.Id));
                if (UI::MenuRow(
                    AudioTrackLabel(track),
                    track.Selected,
                    true,
                    false,
                    false))
                {
                    player.SelectAudioTrack(track.Id);
                }
                ImGui::PopID();
            }
        });
    }

    void PlaybackSettings::BuildPlaybackSpeedPage()
    {
        auto& speedPage = AddPage(
            PlaybackSettingsPage::PlaybackSpeed,
            "Playback speed",
            PlaybackSettingsPage::Main);

        auto& choices = speedPage.Add<Group>();
        static constexpr std::array<double, 7> speeds
        {
            0.25,
            0.5,
            0.75,
            1.0,
            1.25,
            1.5,
            2.0
        };

        for (const double speed : speeds)
        {
            choices.Add<ChoiceItem>(
                PlaybackSpeedLabel(speed),
                [this, speed]
                {
                    return std::abs(m_App.Player().Speed() - speed) < 0.001;
                },
                [this, speed]
                {
                    m_App.Player().SetSpeed(speed);
                });
        }
    }

    void PlaybackSettings::BuildPlaybackPage()
    {
        auto& playback = AddPage(
            PlaybackSettingsPage::Playback,
            "Playback settings",
            PlaybackSettingsPage::Main);

        auto& group = playback.Add<Group>();
        group.Add<MenuItem>(
            "Subtitle settings",
            [this]
            {
                Open(PlaybackSettingsPage::SubtitleCustomization);
            });
        group.Add<MenuItem>(
            "Video settings",
            [this]
            {
                Open(PlaybackSettingsPage::Video);
            });
    }

    void PlaybackSettings::BuildSubtitleCustomizationPage()
    {
        auto& page = AddPage(
            PlaybackSettingsPage::SubtitleCustomization,
            "Subtitle settings",
            PlaybackSettingsPage::Playback);

        page.Add<ImGuiItem>([this]
        {
            auto& player = m_App.Player();

            float fontSize =
                static_cast<float>(player.SubtitleFontSize());
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::SliderFloat(
                "##FrontendSubtitleFontSize",
                &fontSize,
                16.0f,
                96.0f,
                "Font size: %.0f px"))
            {
                player.SetSubtitleFontSize(fontSize);
            }

            float delay =
                static_cast<float>(player.SubtitleDelay());
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::SliderFloat(
                "##FrontendSubtitleDelay",
                &delay,
                -30.0f,
                30.0f,
                "Delay: %+.2f s"))
            {
                player.SetSubtitleDelay(delay);
            }

            float position =
                static_cast<float>(player.SubtitlePosition());
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::SliderFloat(
                "##FrontendSubtitlePosition",
                &position,
                0.0f,
                150.0f,
                "Position: %.0f%%"))
            {
                player.SetSubtitlePosition(position);
            }

            //ImGui::TextDisabled("100%% is the subtitle track's original position.");
            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            if (ImGui::Button(
                "Reset subtitle settings",
                ImVec2(-FLT_MIN, 0.0f)))
            {
                player.ResetSubtitleCustomization();
            }
        });
    }

    void PlaybackSettings::BuildVideoPages()
    {
        auto& video = AddPage(
            PlaybackSettingsPage::Video,
            "Video settings",
            PlaybackSettingsPage::Playback);

        auto& controls = video.Add<Group>();
        controls.Add<MenuItem>(
            [this]
            {
                return std::string("Aspect ratio: ") +
                    m_App.Player().AspectRatio();
            },
            [this]
            {
                Open(PlaybackSettingsPage::AspectRatio);
            });

        video.Add<ImGuiItem>([this]
        {
            auto& player = m_App.Player();

            //ImGui::Spacing();

            float scale =
                static_cast<float>(player.VideoScale());
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::SliderFloat(
                "##FrontendVideoScale",
                &scale,
                50.0f,
                200.0f,
                "Video size: %.0f%%"))
            {
                player.SetVideoScale(scale);
            }

            //ImGui::TextDisabled("100%% is the normal fitted video size.");
            //ImGui::TextDisabled("Larger values zoom and may crop the edges.");
            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            if (ImGui::Button(
                "Reset video settings",
                ImVec2(-FLT_MIN, 0.0f)))
            {
                player.ResetVideoSize();
            }
        });

        auto& aspectRatio = AddPage(
            PlaybackSettingsPage::AspectRatio,
            "Aspect ratio",
            PlaybackSettingsPage::Video);

        auto& choices = aspectRatio.Add<Group>();
        static constexpr std::array<const char*, 9> aspectRatios
        {
            "Default",
            "16:9",
            "4:3",
            "1:1",
            "16:10",
            "2.21:1",
            "2.35:1",
            "2.39:1",
            "5:4"
        };

        for (const char* ratio : aspectRatios)
        {
            const std::string value = ratio;
            choices.Add<ChoiceItem>(
                value,
                [this, value]
                {
                    return m_App.Player().AspectRatio() == value;
                },
                [this, value]
                {
                    m_App.Player().SetAspectRatio(value);
                });
        }
    }
}
