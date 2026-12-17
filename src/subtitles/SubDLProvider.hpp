#pragma once
#include "ISubtitleProvider.hpp"
#include "../network/HttpSession.hpp"

namespace MeowTV
{
    class SubDLProvider final : public ISubtitleProvider
    {
    public:
        SubDLProvider();
        ~SubDLProvider();

        bool Search(std::string_view query, std::vector<OnlineSubtitleResult>& results, std::string& error) override;

        std::vector<std::string> Download(const OnlineSubtitleResult& subtitle, std::string& error) override;

    private:
        void ClearDownloads();

        static std::string ResponseError(const HttpResponse& response);
        static std::string SiteUrl(std::string_view path);
        static std::string SafeFileName(std::string_view fileName);

    private:
        HttpSession m_SiteHttp;
        HttpSession m_DownloadHttp;
    };
}
