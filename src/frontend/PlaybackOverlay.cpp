#include "PlaybackOverlay.hpp"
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
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <string>
#include <utility>
#include <vector>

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

    std::string FitTextWithEllipsis(
        const std::string& text,
        float wrapWidth,
        float maxHeight)
    {
        if (text.empty() || wrapWidth <= 0.0f || maxHeight <= 0.0f)
            return {};

        const auto heightOf = [wrapWidth](const std::string& value)
            {
                return ImGui::CalcTextSize(
                    value.c_str(),
                    value.c_str() + value.size(),
                    false,
                    wrapWidth).y;
            };

        if (heightOf(text) <= maxHeight)
            return text;

        constexpr char ellipsis[] = "...";
        if (heightOf(ellipsis) > maxHeight)
            return {};

        // Build UTF-8 character boundaries so truncation never splits a
        // multi-byte character. Binary search finds the longest fitting prefix.
        std::vector<std::size_t> boundaries;
        boundaries.reserve(text.size() + 1);
        boundaries.push_back(0);

        for (std::size_t i = 0; i < text.size();)
        {
            const auto lead = static_cast<unsigned char>(text[i]);
            std::size_t length = 1;
            if ((lead & 0xE0) == 0xC0)
                length = 2;
            else if ((lead & 0xF0) == 0xE0)
                length = 3;
            else if ((lead & 0xF8) == 0xF0)
                length = 4;

            i = std::min(text.size(), i + length);
            boundaries.push_back(i);
        }

        const auto makeCandidate = [&text, &boundaries](std::size_t index)
            {
                std::size_t length = boundaries[index];
                while (length > 0 &&
                       std::isspace(static_cast<unsigned char>(text[length - 1])))
                {
                    --length;
                }
                return text.substr(0, length) + "...";
            };

        std::size_t low = 0;
        std::size_t high = boundaries.size() - 1;
        while (low < high)
        {
            const std::size_t middle = low + (high - low + 1) / 2;
            if (heightOf(makeCandidate(middle)) <= maxHeight)
                low = middle;
            else
                high = middle - 1;
        }

        return makeCandidate(low);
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
    PlaybackOverlay::PlaybackOverlay(Application& app) :
        m_App(app),
        m_Builder(new ItemDetailsBuilder(app))
    {
    }

    PlaybackOverlay::~PlaybackOverlay()
    {
        ResetImage();
        if (m_FallbackTexture != 0)
            glDeleteTextures(1, &m_FallbackTexture);
        delete m_Builder;
    }

    void PlaybackOverlay::ResetImage()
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

    void PlaybackOverlay::SetItem(std::shared_ptr<LibraryItem> item)
    {
        if (m_Item == item)
            return;

        ResetImage();
        m_Item = std::move(item);
        m_PlaybackItemDetails = {};
        m_DetailsLoaded = false;
        m_XtreamMovieDetailsLoaded = false;
    }

    void PlaybackOverlay::UpdatePoster(const std::string& url)
    {
        if (url != m_ImageUrl)
        {
            ResetImage();
            m_ImageUrl = url;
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

    void PlaybackOverlay::Draw()
    {
        const auto item = m_App.Playback().Current();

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
            m_DetailsLoaded = m_Builder->Build(m_Item, m_PlaybackItemDetails);
            if (m_DetailsLoaded && xtreamMovieDetailsLoaded)
                m_XtreamMovieDetailsLoaded = true;
        }

        if (!m_DetailsLoaded)
            return;

        DrawPlaybackItemDetails();
    }

    void PlaybackOverlay::DrawPlaybackLiveItemDetails(
        float bottom, float availableWidth, float rightLimit)
    {
        if (!m_Item || m_Item->ItemType() != LibraryItemType::Media)
            return;

        const auto& media = *static_cast<const Media*>(m_Item.get());
        if (media.Type != MediaType::Live)
            return;

        const auto currentPrograms =
            m_App.GetWorkspace().Guide().GetCurrentPrograms(media);
        std::vector<std::shared_ptr<EPGProgram>> programs;
        programs.reserve(currentPrograms.size());
        for (const auto& program : currentPrograms)
        {
            if (program)
                programs.push_back(program);
        }
        if (programs.empty())
            return;

        const ImVec2 windowPosition = ImGui::GetWindowPos();
        const float lineHeight = ImGui::GetTextLineHeight();

        for (std::size_t i = 0; i < programs.size(); ++i)
        {
            const float remainingHeight = bottom - ImGui::GetCursorScreenPos().y;
            const std::size_t remainingPrograms = programs.size() - i;
            if (remainingHeight < lineHeight || availableWidth <= 0.0f)
                break;

            // Give every remaining program a share of the remaining area.
            // Unused space is naturally reclaimed when a description is short.
            const float slotHeight = remainingHeight / static_cast<float>(remainingPrograms);
            const auto& program = *programs[i];
            const std::string start = FormatProgramTime(program.StartTimestamp);
            const std::string stop = FormatProgramTime(program.StopTimestamp);
            std::string time;
            if (!start.empty() && !stop.empty())
                time = start + " - " + stop;
            else if (!start.empty())
                time = start;

            const ImVec2 pos = ImGui::GetCursorScreenPos();
            const float timeWidth = ImGui::CalcTextSize(time.c_str()).x;
            const float nameRight = pos.x + std::max(0.0f, availableWidth - timeWidth - (time.empty() ? 0.0f : MeowTV::UI::Scale(6.0f)));
            const ImVec4 nameClip(pos.x, pos.y, nameRight, pos.y + lineHeight);
            const ImVec4 timeClip(pos.x, pos.y, pos.x + availableWidth, pos.y + lineHeight);
            ImDrawList* drawList = ImGui::GetWindowDrawList();
            if (!program.Name.empty())
            {
                const std::string name = FitTextWithEllipsis(
                    program.Name, std::max(0.0f, nameRight - pos.x), lineHeight);
                if (!name.empty())
                    drawList->AddText(ImGui::GetFont(), ImGui::GetFontSize(), pos, ImGui::GetColorU32(ImGuiCol_Text), name.c_str(), nullptr, 0.0f, &nameClip);
            }
            if (!time.empty())
            {
                const float timeX = pos.x + availableWidth - timeWidth;
                drawList->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(timeX, pos.y), ImGui::GetColorU32(ImGuiCol_TextDisabled), time.c_str(), nullptr, 0.0f, &timeClip);
            }
            ImGui::Dummy(ImVec2(availableWidth, lineHeight));

            const float descriptionHeight = std::max(0.0f, slotHeight - lineHeight - MeowTV::UI::Scale(1.0f));
            if (!program.Description.empty() && descriptionHeight >= lineHeight)
            {
                const std::string description = FitTextWithEllipsis(
                    program.Description, availableWidth, descriptionHeight);
                if (!description.empty())
                {
                    ImGui::PushTextWrapPos((rightLimit - windowPosition.x));
                    ImGui::TextWrapped("%s", description.c_str());
                    ImGui::PopTextWrapPos();
                }
            }
        }
    }

	void PlaybackOverlay::DrawPlaybackItemDetails()
	{
        const auto& details = m_PlaybackItemDetails;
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

        const ImVec2 posterSize(
            UI::Scale(90.0f),
            UI::Scale(135.0f));
        const ImVec2 posterPosition = ImGui::GetCursorScreenPos();
        const float posterBottom = posterPosition.y + posterSize.y;
        const bool isLiveMedia = m_Item &&
            m_Item->ItemType() == LibraryItemType::Media &&
            static_cast<const Media*>(m_Item.get())->Type == MediaType::Live;

        // Keep posterBottom tied to the maximum poster area so the overlay's
        // bottom alignment remains unchanged.
        const char* posterPlaceholder = m_ImageUrl.empty()
            ? (isLiveMedia ? "No logo" : "No poster")
            : (m_ImageRequestCompleted
                ? (isLiveMedia ? "Logo unavailable" : "Poster unavailable")
                : (isLiveMedia ? "Loading logo" : "Loading poster"));

        // Keep the overlay's existing internal layout. After drawing, its
        // complete bottom (image or text, whichever is lower) is aligned to
        // posterBottom by moving all overlay vertices together.
        ImDrawList* overlayDrawList = ImGui::GetWindowDrawList();
        const int overlayVertexStart = overlayDrawList->VtxBuffer.Size;
        const ImVec2 imageSize = DrawPoster(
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
        appendMetadata(details.rating, "★ ");
        appendMetadata(details.age_rating);

        if (!metadata.empty())
        {
            ImGui::TextDisabled("%s", metadata.c_str());
            ImGui::Spacing();
        }

        const ImVec2 descriptionPosition = ImGui::GetCursorScreenPos();
        const float availableHeight = posterBottom - descriptionPosition.y;

        // Keep the same horizontal inset on both sides of the overlay.
        // The poster's left edge defines the inset on the left; use it
        // again to calculate the description's right edge.
        // PlaybackControls clips this draw to the actual video surface.
        // Use that rectangle rather than the enclosing ImGui window, which
        // can be larger than the inline video area.
        const ImDrawList* drawList = ImGui::GetWindowDrawList();
        const ImVec2 surfaceMin = drawList->GetClipRectMin();
        const ImVec2 surfaceMax = drawList->GetClipRectMax();
        const ImVec2 windowPosition = ImGui::GetWindowPos();
        const float leftMargin = posterPosition.x - surfaceMin.x;
        const float rightLimit = surfaceMax.x - leftMargin;
        const float availableWidth = std::max(
            0.0f,
            std::min(
                ImGui::GetContentRegionAvail().x,
                rightLimit - descriptionPosition.x));

        // Use the same right boundary for actual rendering as for
        // the ellipsis measurement above.
        if (isLiveMedia)
        {
            DrawPlaybackLiveItemDetails(posterBottom, availableWidth, rightLimit);
        }
        else
        {
            ImGui::PushTextWrapPos(rightLimit - windowPosition.x);
            if (!details.description.empty())
            {
                const std::string description = FitTextWithEllipsis(
                    details.description, availableWidth, availableHeight);
                if (!description.empty())
                    ImGui::TextWrapped("%s", description.c_str());
            }
            ImGui::PopTextWrapPos();
        }

        ImGui::EndGroup();

        const float textBottom = ImGui::GetItemRectMax().y;
        const float imageBottom = posterPosition.y + imageSize.y;
        const float overlayBottom = std::max(imageBottom, textBottom);
        const float verticalOffset = std::max(0.0f, posterBottom - overlayBottom);
        if (verticalOffset > 0.0f)
        {
            // Translate the image and every text line as one unit. This does
            // not change spacing, wrapping, or ordering between overlay items.
            for (int i = overlayVertexStart; i < overlayDrawList->VtxBuffer.Size; ++i)
                overlayDrawList->VtxBuffer[i].pos.y += verticalOffset;

            ImVec2 cursorPosition = ImGui::GetCursorScreenPos();
            cursorPosition.y += verticalOffset;
            ImGui::SetCursorScreenPos(cursorPosition);
        }

        ImGui::Spacing();
	}
}
