#include "MediaDetailsView.hpp"
#include "UI.hpp"
#include "MeowTVLogo.hpp"
#include "../app/Application.hpp"
#include "../media/Media.hpp"
#include "../epg/EPGProgram.hpp"
#include "../renderer/OpenGL.hpp"
#include "../tasks/ImageDownloadTask.hpp"
#include <GL/gl.h>
#include <imgui.h>
#include <algorithm>
#include <cstdint>
#include <ctime>
#include <string>
#include <utility>

namespace
{
    bool UploadTexture(const MeowTV::DownloadedImage& image, unsigned int& texture)
    {
        if (!image.Valid())
            return false;

        GLint previousTexture = 0;
        GLint previousUnpackAlignment = 4;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
        glGetIntegerv(GL_UNPACK_ALIGNMENT, &previousUnpackAlignment);

        GLuint newTexture = 0;
        glGenTextures(1, &newTexture);
        if (newTexture == 0)
            return false;

        glBindTexture(GL_TEXTURE_2D, newTexture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_WRAP_S,
            MeowTV::OpenGL::ClampToEdge);
        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_WRAP_T,
            MeowTV::OpenGL::ClampToEdge);

        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            MeowTV::OpenGL::Rgba8,
            image.Width,
            image.Height,
            0,
            GL_RGBA,
            GL_UNSIGNED_BYTE,
            image.Pixels.data());

        glPixelStorei(GL_UNPACK_ALIGNMENT, previousUnpackAlignment);
        glBindTexture(
            GL_TEXTURE_2D,
            static_cast<GLuint>(std::max(0, previousTexture)));

        texture = newTexture;
        return true;
    }

    std::string FormatProgramTime(std::int64_t timestamp)
    {
        if (timestamp <= 0)
            return {};

        const std::time_t value = static_cast<std::time_t>(timestamp);
        std::tm localTime{};
        if (localtime_s(&localTime, &value) != 0)
            return {};

        char buffer[16]{};
        if (std::strftime(buffer, sizeof(buffer), "%H:%M", &localTime) == 0)
            return {};
        return buffer;
    }

    void DrawProgramHeader(const MeowTV::EPGProgram& program)
    {
        const std::string start = FormatProgramTime(program.StartTimestamp);
        const std::string stop = FormatProgramTime(program.StopTimestamp);
        std::string time;
        if (!start.empty() && !stop.empty())
            time = start + " - " + stop;
        else if (!start.empty())
            time = start;

        const ImVec2 pos = ImGui::GetCursorScreenPos();
        const float width = ImGui::GetContentRegionAvail().x;
        const float lineHeight = ImGui::GetTextLineHeight();
        const ImVec2 timeSize = ImGui::CalcTextSize(time.c_str());
        const float timeX = pos.x + std::max(0.0f, width - timeSize.x);
        const ImVec4 nameClip(pos.x, pos.y, std::max(pos.x, timeX - MeowTV::UI::Scale(6.0f)), pos.y + lineHeight);
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        if (!program.Name.empty())
            drawList->AddText(ImGui::GetFont(), ImGui::GetFontSize(), pos, ImGui::GetColorU32(ImGuiCol_Text), program.Name.c_str(), nullptr, 0.0f, &nameClip);
        if (!time.empty())
            drawList->AddText(ImVec2(timeX, pos.y), ImGui::GetColorU32(ImGuiCol_TextDisabled), time.c_str());
        ImGui::Dummy(ImVec2(width, lineHeight));
    }

    ImVec2 DrawPoster(
        unsigned int texture,
        const ImVec2& maxSize,
        const char* placeholder,
        int imageWidth = 0,
        int imageHeight = 0)
    {
        const ImVec2 min = ImGui::GetCursorScreenPos();
        ImVec2 imageSize = maxSize;

        if (texture != 0 && imageWidth > 0 && imageHeight > 0)
        {
            const float scale = std::min(
                maxSize.x / static_cast<float>(imageWidth),
                maxSize.y / static_cast<float>(imageHeight));
            imageSize = ImVec2(
                imageWidth * scale,
                imageHeight * scale);
        }

        ImGui::Dummy(ImVec2(
            maxSize.x,
            texture != 0 ? imageSize.y : maxSize.y));
        const ImVec2 max(min.x + maxSize.x, min.y + maxSize.y);
        ImDrawList* drawList = ImGui::GetWindowDrawList();

        if (texture != 0)
        {
            const ImVec2 imageMin(
                min.x + (maxSize.x - imageSize.x) * 0.5f,
                min.y);
            drawList->AddImage(
                static_cast<ImTextureID>(static_cast<std::uintptr_t>(texture)),
                imageMin,
                ImVec2(imageMin.x + imageSize.x, imageMin.y + imageSize.y),
                ImVec2(0.0f, 0.0f),
                ImVec2(1.0f, 1.0f),
                ImGui::GetColorU32(ImVec4(1.0f, 1.0f, 1.0f, 1.0f)));
            return imageSize;
        }

        drawList->AddRectFilled(
            min, max, ImGui::GetColorU32(ImGuiCol_FrameBg), MeowTV::UI::Scale(4.0f));
        drawList->AddRect(
            min,
            max,
            ImGui::GetColorU32(ImGuiCol_Border),
            MeowTV::UI::Scale(4.0f),
            ImDrawFlags_None,
            MeowTV::UI::Scale(1.0f));
        const ImVec2 textSize = ImGui::CalcTextSize(placeholder);
        drawList->AddText(
            ImVec2(
                min.x + (maxSize.x - textSize.x) * 0.5f,
                min.y + (maxSize.y - textSize.y) * 0.5f),
            ImGui::GetColorU32(ImGuiCol_TextDisabled),
            placeholder);
        return imageSize;
    }
}

namespace MeowTV::Views
{
    MediaDetailsView::MediaDetailsView(Application& app) :
        m_App(app),
        m_Builder(new ItemDetailsBuilder(app))
    {
    }

	MediaDetailsView::~MediaDetailsView()
	{
		ResetImage();
        if (m_FallbackTexture != 0)
            glDeleteTextures(1, &m_FallbackTexture);
		delete m_Builder;
	}

    void MediaDetailsView::ResetImage()
    {
        if (m_Texture != 0)
        {
            glDeleteTextures(1, &m_Texture);
            m_Texture = 0;
        }

        m_ImageUrl.clear();
        m_ImageWidth = 0;
        m_ImageHeight = 0;
        m_ImageRequestStarted = false;
        m_ImageRequestCompleted = false;
    }

    void MediaDetailsView::SetItem(std::shared_ptr<LibraryItem> item)
    {
        if (m_Item == item)
            return;

        ResetImage();
        m_Item = std::move(item);
        m_SelectedItemDetails = {};
        m_DetailsLoaded = false;
        m_XtreamMovieDetailsLoaded = false;
    }

    void MediaDetailsView::UpdatePoster(const std::string& posterUrl)
    {
        if (posterUrl != m_ImageUrl)
        {
            ResetImage();
            m_ImageUrl = posterUrl;
        }

        if (!m_ImageUrl.empty() && !m_ImageRequestStarted)
        {
            m_App.DownloadImageAsync(m_ImageUrl);
            m_ImageRequestStarted = true;
        }

        if (m_Texture == 0 && m_ImageRequestStarted && !m_ImageUrl.empty())
        {
            DownloadedImage downloaded;
            if (m_App.GetDownloadedImage(m_ImageUrl, downloaded))
            {
                m_ImageRequestCompleted = true;
                if (downloaded.Valid() && UploadTexture(downloaded, m_Texture))
                {
                    m_ImageWidth = downloaded.Width;
                    m_ImageHeight = downloaded.Height;
                }
            }
        }
    }

    void MediaDetailsView::Draw()
    {
        const auto item = m_App.GetWorkspace().SelectedItem();

        SetItem(item);

        if (!m_Item)
            return;

        bool xtreamMovieDetailsLoaded = false;
        if (m_Item->ItemType() == LibraryItemType::Media)
        {
            const auto& media = *static_cast<const Media*>(m_Item.get());
            xtreamMovieDetailsLoaded = media.Provider == ProviderType::Xtream && media.Type == MediaType::Movie && media.DetailsLoaded;
        }

        // Build the normal/fallback details immediately. If this Xtream movie's
        // extended_info finishes loading later, rebuild exactly once to include it.
        if (!m_DetailsLoaded || (xtreamMovieDetailsLoaded && !m_XtreamMovieDetailsLoaded))
        {
            m_DetailsLoaded = m_Builder->Build(m_Item, m_SelectedItemDetails);
            if (m_DetailsLoaded && xtreamMovieDetailsLoaded)
                m_XtreamMovieDetailsLoaded = true;
        }

        if (!m_DetailsLoaded)
            return;

        DrawSelectedItemDetails();
    }

    void MediaDetailsView::DrawSelectedLiveItemDetails()
    {
        if (!m_Item || m_Item->ItemType() != LibraryItemType::Media)
            return;

        const auto& media = *static_cast<const Media*>(m_Item.get());
        if (media.Type != MediaType::Live)
            return;

        const auto currentPrograms =
            m_App.GetWorkspace().Guide().GetCurrentPrograms(media);
        for (const auto& program : currentPrograms)
        {
            if (!program)
                continue;

            DrawProgramHeader(*program);
            if (!program->Description.empty())
                ImGui::TextWrapped("%s", program->Description.c_str());
        }
    }

    void MediaDetailsView::DrawSelectedItemDetails()
    {
        const auto& details = m_SelectedItemDetails;
        UpdatePoster(details.poster_url);

        const DownloadedImage* fallbackImage = nullptr;
        if (m_Texture == 0)
        {
            const auto& logo = GetMeowTVLogoImage();
            if (logo.Valid())
            {
                if (m_FallbackTexture == 0)
                    UploadTexture(logo, m_FallbackTexture);
                if (m_FallbackTexture != 0)
                    fallbackImage = &logo;
            }
        }
        const unsigned int displayTexture = m_Texture != 0
            ? m_Texture : m_FallbackTexture;
        const int displayImageWidth = m_Texture != 0
            ? m_ImageWidth : (fallbackImage ? fallbackImage->Width : 0);
        const int displayImageHeight = m_Texture != 0
            ? m_ImageHeight : (fallbackImage ? fallbackImage->Height : 0);

        const bool isLiveMedia = m_Item &&
            m_Item->ItemType() == LibraryItemType::Media &&
            static_cast<const Media*>(m_Item.get())->Type == MediaType::Live;

        const ImVec2 posterSize(
            UI::Scale(140.0f),
            UI::Scale(210.0f));
        const char* posterPlaceholder = m_ImageUrl.empty()
            ? (isLiveMedia ? "No logo" : "No poster")
            : (m_ImageRequestCompleted
                ? (isLiveMedia ? "Logo unavailable" : "Poster unavailable")
                : (isLiveMedia ? "Loading logo" : "Loading poster"));
        DrawPoster(
            displayTexture, posterSize, posterPlaceholder,
            displayImageWidth, displayImageHeight);
        ImGui::SameLine();
        ImGui::BeginGroup();

        if (!details.name.empty())
            ImGui::TextWrapped("%s", details.name.c_str());

        std::string metadata;
        const auto appendMetadata = [&metadata](
            const std::string& value, const std::string& prefix = {})
            {
                if (value.empty())
                    return;

                char* end = nullptr;
                const double numericValue = std::strtod(value.c_str(), &end);
                const bool isNumeric =
                    end != value.c_str() && end && *end == '\0';
                if (isNumeric && numericValue == 0.0)
                    return;

                if (!metadata.empty())
                    metadata += "  ·  ";
                metadata += prefix;
                metadata += value;
            };
        appendMetadata(details.year);
        appendMetadata(details.duration);
        appendMetadata(details.rating, "★ ");
        appendMetadata(details.age_rating);
        appendMetadata(details.episode_count, "Episodes: ");
        if (!metadata.empty())
        {
            ImGui::TextDisabled("%s", metadata.c_str());
            ImGui::Spacing();
        }

        if (!isLiveMedia && !details.description.empty())
            ImGui::TextWrapped("%s", details.description.c_str());

        DrawSelectedLiveItemDetails();

        if (!details.genre.empty())
            ImGui::TextWrapped("Genre: %s", details.genre.c_str());
        if (!details.release_date.empty())
            ImGui::TextWrapped("Release date: %s", details.release_date.c_str());
        if (!details.actor.empty())
            ImGui::TextWrapped("Cast: %s", details.actor.c_str());
        if (!details.director.empty())
            ImGui::TextWrapped("Director: %s", details.director.c_str());

        ImGui::EndGroup();
        ImGui::Spacing();
    }
}
