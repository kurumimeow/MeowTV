#pragma once
#include "../../network/HttpSession.hpp"
#include <optional>
#include <string>
#include <string_view>

namespace MeowTV
{
    class M3UProfile;

    class M3UApi
    {
    public:
        explicit M3UApi(const M3UProfile& profile);

        std::optional<std::string> GetPlaylist() const;
        std::optional<std::string> GetXMLTV() const;

    private:
        enum class ResponseType
        {
            Playlist,
            XMLTV
        };

        std::optional<std::string> Request(std::string_view url, ResponseType responseType) const;

        static std::string BuildXMLTVApiUrl(std::string_view playlistUrl);

    private:
        const M3UProfile& m_Profile;
        mutable HttpSession m_Http;
    };
}
