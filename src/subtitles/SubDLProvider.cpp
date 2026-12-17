#include "SubDLProvider.hpp"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <format>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace MeowTV
{
    namespace
    {
        constexpr std::string_view SubDLSite = "https://subdl.com";
        constexpr std::string_view SubDLSearch = "https://subdl.com/search/";
        constexpr std::string_view SubDLDownload = "https://dl.subdl.com/subtitle/";

        std::string DecodeHtml(std::string_view text)
        {
            std::string result;
            result.reserve(text.size());

            for (std::size_t index = 0; index < text.size();)
            {
                if (text[index] != '&')
                {
                    result += text[index++];
                    continue;
                }

                const auto semicolon = text.find(';', index + 1);

                if (semicolon == std::string_view::npos || semicolon - index > 10)
                {
                    result += text[index++];
                    continue;
                }

                const auto entity = text.substr(index, semicolon - index + 1);

                if (entity == "&amp;")
                    result += '&';
                else if (entity == "&quot;")
                    result += '"';
                else if (entity == "&#39;" || entity == "&apos;")
                    result += '\'';
                else if (entity == "&lt;")
                    result += '<';
                else if (entity == "&gt;")
                    result += '>';
                else
                    result.append(entity);

                index = semicolon + 1;
            }

            return result;
        }

        std::string CollapseWhitespace(std::string_view text)
        {
            std::string result;
            result.reserve(text.size());

            bool whitespace = false;

            for (const unsigned char character : text)
            {
                if (std::isspace(character))
                {
                    whitespace = !result.empty();
                    continue;
                }

                if (whitespace)
                {
                    result += ' ';
                    whitespace = false;
                }

                result += static_cast<char>(character);
            }

            while (!result.empty() && result.back() == ' ')
            {
                result.pop_back();
            }

            return result;
        }

        std::string StripTags(std::string_view html)
        {
            std::string text;
            text.reserve(html.size());

            bool insideTag = false;

            for (const char character : html)
            {
                if (character == '<')
                {
                    insideTag = true;
                    text += ' ';
                    continue;
                }

                if (character == '>')
                {
                    insideTag = false;
                    text += ' ';
                    continue;
                }

                if (!insideTag)
                    text += character;
            }

            return CollapseWhitespace(DecodeHtml(text));
        }

        std::string AttributeValue(std::string_view tag, std::string_view name)
        {
            std::string pattern(name);
            pattern += '=';

            const auto attribute = tag.find(pattern);

            if (attribute == std::string_view::npos)
                return {};

            auto value = attribute + pattern.size();

            if (value >= tag.size())
                return {};

            const char quote = tag[value];

            if (quote != '"' && quote != '\'')
                return {};

            ++value;

            const auto end = tag.find(quote, value);

            if (end == std::string_view::npos)
                return {};

            return DecodeHtml(tag.substr(value, end - value));
        }

        std::string AnchorText(std::string_view html, std::size_t anchorStart)
        {
            const auto tagEnd = html.find('>', anchorStart);

            if (tagEnd == std::string_view::npos)
                return {};

            const auto anchorEnd = html.find("</a>", tagEnd + 1);

            if (anchorEnd == std::string_view::npos)
                return {};

            return StripTags(html.substr(tagEnd + 1, anchorEnd - tagEnd - 1));
        }

        std::string LanguageCode(std::string_view text)
        {
            if (text == "Ukrainian" || text == "ukranian")
            {
                return "uk";
            }

            // Language headings on SubDL are links such as
            // "EN English" or "ES Spanish; Castilian".
            if (text.size() < 4 ||
                text.size() > 48 ||
                text[2] != ' ' ||
                !std::isupper(static_cast<unsigned char>(text[0])) ||
                !std::isupper(static_cast<unsigned char>(text[1])))
            {
                return {};
            }

            for (std::size_t index = 3; index < text.size(); ++index)
            {
                if (std::isdigit(static_cast<unsigned char>(text[index])))
                {
                    return {};
                }
            }

            std::string language = std::string(text.substr(0, 2));

            std::ranges::transform(
                language,
                language.begin(),
                [](unsigned char character)
                {
                    return static_cast<char>(
                        std::tolower(character));
                });

            return language;
        }

        struct LanguageMarker
        {
            std::size_t Position = 0;
            std::string Language;
        };

        std::vector<LanguageMarker> FindLanguageMarkers(std::string_view html)
        {
            std::vector<LanguageMarker> markers;
            std::size_t position = 0;

            while (true)
            {
                const auto anchorStart = html.find("<a", position);

                if (anchorStart == std::string_view::npos)
                    break;

                const auto tagEnd = html.find('>', anchorStart);
                const auto anchorEnd = html.find("</a>", anchorStart);

                if (tagEnd == std::string_view::npos || anchorEnd == std::string_view::npos)
                {
                    break;
                }

                const auto tag = html.substr(anchorStart, tagEnd - anchorStart + 1);

                const std::string href = AttributeValue(tag, "href");

                if (href.find("/subtitle/") != std::string::npos)
                {
                    const std::string language = LanguageCode(AnchorText(html, anchorStart));

                    if (!language.empty())
                    {
                        markers.push_back({ anchorStart, language });
                    }
                }

                position = anchorEnd + 4;
            }

            return markers;
        }


        void ParseSubtitlePage(std::string_view html, std::vector<OnlineSubtitleResult>& results)
        {
            const auto languageMarkers = FindLanguageMarkers(html);

            std::size_t languageIndex = 0;
            std::string language;
            std::size_t position = 0;

            while (true)
            {
                const auto detail = html.find("/s/info/", position);

                if (detail == std::string_view::npos)
                    break;

                while (languageIndex < languageMarkers.size() &&
                    languageMarkers[languageIndex].Position < detail)
                {
                    language = languageMarkers[languageIndex].Language;
                    ++languageIndex;
                }

                const auto anchorStart = html.rfind("<a", detail);

                const auto tagEnd = html.find('>', detail);

                if (anchorStart == std::string_view::npos ||
                    tagEnd == std::string_view::npos)
                {
                    position = detail + 8;
                    continue;
                }

                const auto tag = html.substr(anchorStart, tagEnd - anchorStart + 1);

                std::string href = AttributeValue(tag, "href");
                std::string name = AnchorText(html, anchorStart);

                position = tagEnd + 1;

                if (href.empty() || name.empty())
                    continue;

                const bool duplicate =
                    std::ranges::any_of(
                        results,
                        [&href](const OnlineSubtitleResult& result)
                        {
                            return result.Id == href;
                        });

                if (duplicate)
                    continue;

                OnlineSubtitleResult result;
                result.Id = std::move(href);
                result.FileName = std::move(name);
                result.Language = language;

                results.push_back(std::move(result));
            }
        }


        std::string EncodePathSegment(std::string_view text)
        {
            constexpr char Hex[] = "0123456789ABCDEF";

            std::string result;
            result.reserve(text.size() * 3);

            for (const unsigned char character : text)
            {
                if (std::isalnum(character) ||
                    character == '-' ||
                    character == '_' ||
                    character == '.' ||
                    character == '~')
                {
                    result += static_cast<char>(character);
                    continue;
                }

                result += '%';
                result += Hex[(character >> 4) & 0x0F];
                result += Hex[character & 0x0F];
            }

            return result;
        }

        std::string TitlePagePath(std::string_view href)
        {
            constexpr std::string_view Marker = "/subtitle/";

            const auto marker = href.find(Marker);

            if (marker == std::string_view::npos)
                return {};

            const auto idStart = marker + Marker.size();
            const auto idEnd = href.find('/', idStart);

            if (idEnd == std::string_view::npos)
                return {};

            const auto slugStart = idEnd + 1;
            const auto slugEnd = href.find('/', slugStart);

            if (slugStart >= href.size())
                return {};

            const auto end =
                slugEnd == std::string_view::npos
                    ? href.size()
                    : slugEnd;

            return std::string(
                href.substr(marker, end - marker));
        }

        std::string FindTitlePage(std::string_view html)
        {
            std::size_t position = 0;

            while (true)
            {
                const auto marker = html.find("/subtitle/sd", position);

                if (marker == std::string_view::npos)
                    return {};

                const auto anchorStart = html.rfind("<a", marker);
                const auto tagEnd = html.find('>', marker);

                if (anchorStart == std::string_view::npos ||
                    tagEnd == std::string_view::npos)
                {
                    position = marker + 1;
                    continue;
                }

                const auto tag = html.substr(anchorStart, tagEnd - anchorStart + 1);

                const std::string href = AttributeValue(tag, "href");
                const std::string path = TitlePagePath(href);

                if (!path.empty())
                    return path;

                position = tagEnd + 1;
            }
        }


        std::vector<std::string> FindSeasonPages(std::string_view html, std::string_view titlePage)
        {
            std::vector<std::string> pages;
            std::size_t position = 0;

            while (true)
            {
                const auto anchorStart = html.find("<a", position);

                if (anchorStart == std::string_view::npos)
                    break;

                const auto tagEnd = html.find('>', anchorStart);
                const auto anchorEnd = html.find("</a>", anchorStart);

                if (tagEnd == std::string_view::npos ||
                    anchorEnd == std::string_view::npos)
                {
                    break;
                }

                const auto tag = html.substr(anchorStart, tagEnd - anchorStart + 1);

                std::string href = AttributeValue(tag, "href");

                const std::string text = AnchorText(html, anchorStart);

                position = anchorEnd + 4;

                if (href.starts_with(SubDLSite))
                    href.erase(0, SubDLSite.size());

                std::string prefix(titlePage);
                prefix += '/';

                if (!href.starts_with(prefix))
                    continue;

                const auto suffix = std::string_view(href).substr(prefix.size());

                if (suffix.empty() ||
                    suffix.find('/') != std::string_view::npos ||
                    suffix.find('?') != std::string_view::npos ||
                    suffix.find('#') != std::string_view::npos)
                {
                    continue;
                }

                // SubDL does not always name TV child pages "Season N".
                // Limited series can use labels/paths such as
                // "Limited Series (First Season)" -> "first-season".
                // Accept any direct title child that identifies itself as a
                // season either in the visible label or in the URL slug.
                std::string lowerText = text;
                std::string lowerSuffix(suffix);

                std::ranges::transform(
                    lowerText,
                    lowerText.begin(),
                    [](unsigned char character)
                    {
                        return static_cast<char>(
                            std::tolower(character));
                    });

                std::ranges::transform(
                    lowerSuffix,
                    lowerSuffix.begin(),
                    [](unsigned char character)
                    {
                        return static_cast<char>(
                            std::tolower(character));
                    });

                if (lowerText.find("season") == std::string::npos &&
                    lowerSuffix.find("season") == std::string::npos)
                {
                    continue;
                }

                if (std::ranges::find(pages, href) == pages.end())
                    pages.push_back(std::move(href));
            }

            return pages;
        }


        std::vector<std::string> FindRawDownloadUrls(std::string_view html)
        {
            std::vector<std::string> urls;
            std::size_t position = 0;
            std::string archiveFallback;

            while (true)
            {
                const auto link = html.find(SubDLDownload, position);

                if (link == std::string_view::npos)
                    break;

                const auto anchorStart = html.rfind("<a", link);
                const auto tagEnd = html.find('>', link);

                if (anchorStart == std::string_view::npos ||
                    tagEnd == std::string_view::npos)
                {
                    position = link + SubDLDownload.size();
                    continue;
                }

                const auto tag = html.substr(anchorStart, tagEnd - anchorStart + 1);

                std::string href = AttributeValue(tag, "href");

                position = tagEnd + 1;

                if (!href.starts_with(SubDLDownload))
                    continue;

                const auto path = std::string_view(href).substr(SubDLDownload.size());

                // A raw/mobile subtitle URL has two path components:
                // /subtitle/{subtitle-id}/{file-id}. Packages expose one
                // raw URL per file, so collect all of them instead of
                // downloading the ZIP and adding only one subtitle.
                if (path.find('/') != std::string_view::npos)
                {
                    if (std::ranges::find(urls, href) == urls.end())
                        urls.push_back(std::move(href));

                    continue;
                }

                // Keep the archive only as a fallback for unusual SubDL
                // entries that do not expose individual raw files.
                if (archiveFallback.empty())
                    archiveFallback = std::move(href);
            }

            if (urls.empty() && !archiveFallback.empty())
                urls.push_back(std::move(archiveFallback));

            return urls;
        }

        bool EqualsIgnoreCase(std::string_view left, std::string_view right)
        {
            if (left.size() != right.size())
                return false;

            for (std::size_t index = 0; index < left.size(); ++index)
            {
                if (std::tolower(static_cast<unsigned char>(left[index])) !=
                    std::tolower(static_cast<unsigned char>(right[index])))
                {
                    return false;
                }
            }

            return true;
        }

        int HexDigit(char character)
        {
            if (character >= '0' && character <= '9')
                return character - '0';

            character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));

            if (character >= 'a' && character <= 'f')
                return character - 'a' + 10;

            return -1;
        }

        std::string PercentDecode(std::string_view text)
        {
            std::string result;
            result.reserve(text.size());

            for (std::size_t index = 0; index < text.size();)
            {
                if (text[index] == '%' && index + 2 < text.size())
                {
                    const int high = HexDigit(text[index + 1]);
                    const int low = HexDigit(text[index + 2]);

                    if (high >= 0 && low >= 0)
                    {
                        result += static_cast<char>((high << 4) | low);

                        index += 3;
                        continue;
                    }
                }

                result += text[index++];
            }

            return result;
        }

        std::string ContentDispositionFileName(const HttpResponse& response)
        {
            std::string_view disposition;

            for (const auto& [name, value] : response.Headers)
            {
                if (EqualsIgnoreCase(name, "Content-Disposition"))
                {
                    disposition = value;
                    break;
                }
            }

            if (disposition.empty())
                return {};

            constexpr std::string_view Utf8Prefix = "filename*=UTF-8''";

            auto position = disposition.find(Utf8Prefix);

            if (position != std::string_view::npos)
            {
                position += Utf8Prefix.size();

                auto end = disposition.find(';', position);

                if (end == std::string_view::npos)
                    end = disposition.size();

                return PercentDecode(disposition.substr(position, end - position));
            }

            constexpr std::string_view FileNamePrefix = "filename=";

            position = disposition.find(FileNamePrefix);

            if (position == std::string_view::npos)
                return {};

            position += FileNamePrefix.size();

            if (position >= disposition.size())
                return {};

            if (disposition[position] == '"')
            {
                ++position;

                const auto end = disposition.find('"', position);

                if (end != std::string_view::npos)
                {
                    return std::string(disposition.substr(position, end - position));
                }
            }

            auto end = disposition.find(';', position);

            if (end == std::string_view::npos)
                end = disposition.size();

            return std::string(disposition.substr(position, end - position));
        }

        std::string DetectSubtitleExtension(std::string_view body)
        {
            if (body.starts_with("WEBVTT"))
                return ".vtt";

            if (body.find("[Script Info]") != std::string_view::npos ||
                body.find("Dialogue:") != std::string_view::npos)
            {
                return ".ass";
            }

            if (body.find("<tt") != std::string_view::npos &&
                body.find("<?xml") != std::string_view::npos)
            {
                return ".ttml";
            }

            if (body.starts_with("{1}{1}"))
                return ".sub";

            return ".srt";
        }

        std::string SubtitleKey(std::string_view id)
        {
            constexpr std::string_view Marker = "/s/info/";

            const auto start = id.find(Marker);

            if (start == std::string_view::npos)
                return "subtitle";

            const auto valueStart = start + Marker.size();
            const auto end = id.find('/', valueStart);

            return std::string(
                id.substr(
                    valueStart,
                    end == std::string_view::npos
                        ? id.size() - valueStart
                        : end - valueStart));
        }

        std::filesystem::path ApplicationDirectory(std::error_code& error)
        {
            std::wstring buffer(512, L'\0');

            while (true)
            {
                SetLastError(ERROR_SUCCESS);

                const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));

                if (length == 0)
                {
                    error = std::error_code(static_cast<int>(GetLastError()), std::system_category());

                    return {};
                }

                if (length < buffer.size())
                {
                    error.clear();

                    return std::filesystem::path(buffer.data(), buffer.data() + length).parent_path();
                }

                buffer.resize(buffer.size() * 2);
            }
        }

        std::filesystem::path DownloadRoot(std::error_code& error)
        {
            const auto applicationDirectory = ApplicationDirectory(error);

            if (error || applicationDirectory.empty())
                return {};

            return applicationDirectory / "Subtitles";
        }
    }

    SubDLProvider::SubDLProvider()
    {
        constexpr std::string_view UserAgent = "Mozilla/5.0 (Windows NT 10.0; Win64; x64) MeowTV/1.0";

        m_SiteHttp.SetHeader("Accept", "text/html");
        m_SiteHttp.SetHeader("User-Agent", std::string(UserAgent));

        // Keep the download host in its own session. HttpSession stores
        // cookies by name/value only, so sharing a session across
        // subdl.com and dl.subdl.com would incorrectly forward site
        // cookies to the download host.
        m_DownloadHttp.SetHeader("Accept", "*/*");
        m_DownloadHttp.SetHeader("User-Agent", std::string(UserAgent));

        // Remove downloaded subtitles left behind by an earlier run/crash.
        ClearDownloads();
    }

    SubDLProvider::~SubDLProvider()
    {
        ClearDownloads();
    }

    void SubDLProvider::ClearDownloads()
    {
        std::error_code error;
        const auto root = DownloadRoot(error);

        if (error || root.empty())
            return;

        std::filesystem::remove_all(root, error);
    }

    bool SubDLProvider::Search(std::string_view query, std::vector<OnlineSubtitleResult>& results, std::string& error)
    {
        results.clear();
        error.clear();

        if (query.empty())
        {
            error = "Enter a subtitle search query.";
            return false;
        }

        HttpRequest searchRequest;
        searchRequest.Method = HttpMethod::Get;
        searchRequest.Url = std::string(SubDLSearch) + EncodePathSegment(query);
        searchRequest.Verbose = false;

        const auto searchResponse = m_SiteHttp.Send(searchRequest);

        if (!searchResponse.Success())
        {
            error = ResponseError(searchResponse);
            return false;
        }

        // SubDL can resolve a sufficiently specific search directly to a
        // subtitle title page. In that case there is no second request.
        ParseSubtitlePage(searchResponse.Body, results);

        if (!results.empty())
            return true;

        const std::string pagePath = FindTitlePage(searchResponse.Body);

        if (pagePath.empty())
            return true;

        HttpRequest pageRequest;
        pageRequest.Method = HttpMethod::Get;
        pageRequest.Url = SiteUrl(pagePath);
        pageRequest.Verbose = false;

        const auto pageResponse = m_SiteHttp.Send(pageRequest);

        if (!pageResponse.Success())
        {
            error = ResponseError(pageResponse);
            return false;
        }

        ParseSubtitlePage(pageResponse.Body, results);

        if (!results.empty())
            return true;

        // TV title pages contain season cards instead of subtitle rows.
        // Follow those public season pages and collect their subtitle rows.
        const auto seasonPages = FindSeasonPages(pageResponse.Body, pagePath);

        for (const auto& seasonPage : seasonPages)
        {
            HttpRequest seasonRequest;
            seasonRequest.Method = HttpMethod::Get;
            seasonRequest.Url = SiteUrl(seasonPage);
            seasonRequest.Verbose = false;

            const auto seasonResponse = m_SiteHttp.Send(seasonRequest);

            if (!seasonResponse.Success())
                continue;

            ParseSubtitlePage(seasonResponse.Body, results);
        }

        return true;
    }

    std::vector<std::string> SubDLProvider::Download(const OnlineSubtitleResult& subtitle, std::string& error)
    {
        std::vector<std::string> paths;
        error.clear();

        if (subtitle.Id.empty())
        {
            error = "Invalid subtitle.";
            return paths;
        }

        HttpRequest detailRequest;
        detailRequest.Method = HttpMethod::Get;
        detailRequest.Url = SiteUrl(subtitle.Id);
        detailRequest.Verbose = false;

        const auto detailResponse = m_SiteHttp.Send(detailRequest);

        if (!detailResponse.Success())
        {
            error = ResponseError(detailResponse);
            return paths;
        }

        const auto downloadUrls = FindRawDownloadUrls(detailResponse.Body);

        if (downloadUrls.empty())
        {
            error = "SubDL did not return an anonymous subtitle download link.";
            return paths;
        }

        std::error_code ec;

        const auto root = DownloadRoot(ec);

        if (ec || root.empty())
        {
            error = "Unable to access the subtitle directory.";
            return paths;
        }

        const std::filesystem::path directory = root / SubtitleKey(subtitle.Id);

        std::filesystem::create_directories(directory, ec);

        if (ec)
        {
            error = "Unable to create the subtitle directory.";
            return paths;
        }

        std::size_t fileIndex = 0;
        std::string downloadError;

        for (const std::string& downloadUrl : downloadUrls)
        {
            HttpRequest fileRequest;
            fileRequest.Method = HttpMethod::Get;
            fileRequest.Url = downloadUrl;
            fileRequest.Timeout = 60;
            fileRequest.Headers.Set("Referer", SiteUrl(subtitle.Id));
            fileRequest.Verbose = false;

            const auto fileResponse = m_DownloadHttp.Send(fileRequest);

            if (!fileResponse.Success())
            {
                downloadError = ResponseError(fileResponse);
                continue;
            }

            if (fileResponse.Body.empty())
            {
                downloadError = "SubDL returned an empty subtitle file.";
                continue;
            }

            std::string fileName = SafeFileName(ContentDispositionFileName(fileResponse));

            if (fileName.empty())
                fileName = SafeFileName(subtitle.FileName);

            if (fileName.empty())
                fileName = "subtitle";

            if (std::filesystem::path(fileName).extension().empty())
            {
                fileName += DetectSubtitleExtension(fileResponse.Body);
            }

            std::filesystem::path path = directory / fileName;

            while (std::filesystem::exists(path, ec))
            {
                ++fileIndex;

                const std::filesystem::path original(fileName);

                path =
                    directory /
                    (original.stem().string() +
                        "_" +
                        std::to_string(fileIndex) +
                        original.extension().string());
            }

            ec.clear();

            std::ofstream file(path, std::ios::binary | std::ios::trunc);

            if (!file)
            {
                downloadError = "Unable to create the downloaded subtitle file.";
                continue;
            }

            file.write(fileResponse.Body.data(), static_cast<std::streamsize>(fileResponse.Body.size()));

            if (!file)
            {
                downloadError = "Unable to write the downloaded subtitle file.";
                continue;
            }

            const auto utf8Path = path.u8string();

            paths.emplace_back(reinterpret_cast<const char*>(utf8Path.data()), utf8Path.size());
        }

        if (paths.empty())
        {
            error = !downloadError.empty()
                ? std::move(downloadError)
                : downloadUrls.size() > 1
                    ? "Unable to download the files in this subtitle package."
                    : "Unable to download the subtitle file.";
        }

        return paths;
    }

    std::string SubDLProvider::ResponseError(const HttpResponse& response)
    {
        if (!response.TransportError.empty())
            return response.TransportError;

        if (response.StatusCode == 429)
        {
            return "SubDL request limit reached. Try again later.";
        }

        if (response.StatusCode > 0)
        {
            return std::format("SubDL request failed (HTTP {}).", response.StatusCode);
        }

        return "Unable to reach SubDL.";
    }

    std::string SubDLProvider::SiteUrl(std::string_view path)
    {
        if (path.starts_with("http://") || path.starts_with("https://"))
        {
            return std::string(path);
        }

        std::string url(SubDLSite);

        if (!path.empty() && path.front() != '/')
            url += '/';

        url += path;
        return url;
    }

    std::string SubDLProvider::SafeFileName(std::string_view fileName)
    {
        std::string result(fileName);

        for (char& character : result)
        {
            switch (character)
            {
            case '<':
            case '>':
            case ':':
            case '"':
            case '/':
            case '\\':
            case '|':
            case '?':
            case '*':
                character = '_';
                break;

            default:
                break;
            }
        }

        while (!result.empty() && (result.back() == ' ' || result.back() == '.'))
        {
            result.pop_back();
        }

        return result;
    }
}
