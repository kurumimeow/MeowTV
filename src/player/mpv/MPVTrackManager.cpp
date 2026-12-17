#include "MPVTrackManager.hpp"
#include <algorithm>
#include <string>
#include <string_view>
#include <utility>

namespace
{
    const mpv_node* FindMapValue(const mpv_node& node, const char* key)
    {
        if (node.format != MPV_FORMAT_NODE_MAP || !node.u.list || !key)
            return nullptr;

        for (int index = 0; index < node.u.list->num; ++index)
        {
            const char* currentKey = node.u.list->keys[index];
            if (currentKey && std::string_view(currentKey) == key)
                return &node.u.list->values[index];
        }

        return nullptr;
    }

    std::string NodeString(const mpv_node* node)
    {
        if (!node || node->format != MPV_FORMAT_STRING || !node->u.string)
            return {};

        return node->u.string;
    }

    std::int64_t NodeInt64(const mpv_node* node, std::int64_t fallback = -1)
    {
        if (!node)
            return fallback;

        if (node->format == MPV_FORMAT_INT64)
            return node->u.int64;

        if (node->format == MPV_FORMAT_DOUBLE)
            return static_cast<std::int64_t>(node->u.double_);

        return fallback;
    }

    bool NodeFlag(const mpv_node* node, bool fallback = false)
    {
        if (!node)
            return fallback;

        if (node->format == MPV_FORMAT_FLAG)
            return node->u.flag != 0;

        return fallback;
    }

    std::string FileName(std::string_view path)
    {
        const std::size_t separator = path.find_last_of("/\\");

        if (separator == std::string_view::npos)
            return std::string(path);

        return std::string(path.substr(separator + 1));
    }
}

namespace MeowTV
{
    void MPVTrackManager::Bind(mpv_handle* handle)
    {
        m_Handle = handle;
    }

    void MPVTrackManager::ClearTracks()
    {
        m_AudioTracks.clear();
        m_SubtitleTracks.clear();
    }

    void MPVTrackManager::Reset()
    {
        ClearTracks();
        m_LocalSubtitlePaths.clear();
    }

    void MPVTrackManager::Refresh(const mpv_node& trackList)
    {
        ClearTracks();

        if (trackList.format != MPV_FORMAT_NODE_ARRAY || !trackList.u.list)
            return;

        for (int index = 0; index < trackList.u.list->num; ++index)
        {
            const mpv_node& trackNode = trackList.u.list->values[index];
            const std::string type =
                NodeString(FindMapValue(trackNode, "type"));

            if (type != "audio" && type != "sub")
                continue;

            PlayerTrack track;
            track.Id = NodeInt64(FindMapValue(trackNode, "id"));
            track.Title = NodeString(FindMapValue(trackNode, "title"));
            track.Language = NodeString(FindMapValue(trackNode, "lang"));
            track.Codec = NodeString(FindMapValue(trackNode, "codec"));
            track.Selected = NodeFlag(FindMapValue(trackNode, "selected"));

            if (type == "sub")
            {
                track.LocalFile = IsLocalSubtitle(
                    NodeString(FindMapValue(trackNode, "external-filename")));
            }

            if (type == "audio")
                m_AudioTracks.push_back(std::move(track));
            else
                m_SubtitleTracks.push_back(std::move(track));
        }
    }

    const std::vector<PlayerTrack>& MPVTrackManager::AudioTracks() const
    {
        return m_AudioTracks;
    }

    const std::vector<PlayerTrack>& MPVTrackManager::SubtitleTracks() const
    {
        return m_SubtitleTracks;
    }

    void MPVTrackManager::SelectAudioTrack(std::int64_t id)
    {
        SetTrackProperty("aid", id);
    }

    void MPVTrackManager::SelectSubtitleTrack(std::int64_t id)
    {
        SetTrackProperty("sid", id);
    }

    bool MPVTrackManager::AddSubtitleFile(std::string_view path, bool select)
    {
        if (!m_Handle || path.empty())
            return false;

        const std::string subtitlePath(path);
        const std::string title = FileName(subtitlePath);

        const char* command[]
        {
            "sub-add",
            subtitlePath.c_str(),
            select ? "select" : "auto",
            title.c_str(),
            nullptr
        };

        if (mpv_command(m_Handle, command) < 0)
            return false;

        if (std::find(
            m_LocalSubtitlePaths.begin(),
            m_LocalSubtitlePaths.end(),
            subtitlePath) == m_LocalSubtitlePaths.end())
        {
            m_LocalSubtitlePaths.push_back(subtitlePath);
        }

        return true;
    }

    void MPVTrackManager::SetTrackProperty(const char* property, std::int64_t id)
    {
        if (!m_Handle || !property)
            return;

        // Queue track changes so the UI/render thread does not wait while
        // the playback core switches and re-synchronizes the selected track.
        if (id < 0)
        {
            const char* value = "no";
            mpv_set_property_async(
                m_Handle,
                0,
                property,
                MPV_FORMAT_STRING,
                &value);
        }
        else
        {
            mpv_set_property_async(
                m_Handle,
                0,
                property,
                MPV_FORMAT_INT64,
                &id);
        }
    }

    bool MPVTrackManager::IsLocalSubtitle(std::string_view externalFilename) const
    {
        const std::string externalFileName = FileName(externalFilename);
        if (externalFileName.empty())
            return false;

        return std::any_of(
            m_LocalSubtitlePaths.begin(),
            m_LocalSubtitlePaths.end(),
            [&externalFileName](const std::string& path)
            {
                return FileName(path) == externalFileName;
            });
    }
}
