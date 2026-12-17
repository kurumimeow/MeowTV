#include "MPVPlayer.hpp"
#include "../../renderer/OpenGL.hpp"
#include <mpv/render_gl.h>
#include <algorithm>
#include <iostream>
#include <stdexcept>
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

}

namespace MeowTV
{
    MPVPlayer::MPVPlayer()
    {
        m_Handle = mpv_create();
        if (!m_Handle)
            throw std::runtime_error("Failed to create mpv.");

        m_Settings.Bind(m_Handle);
        m_Tracks.Bind(m_Handle);
        m_SourceController.Bind(m_Handle);
        ConfigureMpv();
    }

    void MPVPlayer::ConfigureMpv()
    {
        if (!m_Handle)
            return;

        // Fast performance baseline profile (disables heavy tone-mapping & debanding)
        mpv_set_option_string(m_Handle, "profile", "fast");

        // Use MeowTV as the Windows audio-session name in Volume Mixer.
        mpv_set_option_string(m_Handle, "audio-client-name", "MeowTV");

        // mpv also updates the audio-session display name from its window title.
        // Override the default "<media title> - mpv" template.
        mpv_set_option_string(m_Handle, "title", "MeowTV");

        mpv_set_option_string(m_Handle, "user-agent", "VLC/3.0.21 LibVLC/3.0.21");
        //mpv_set_option_string(m_Handle, "user-agent", "Wink/1.31.1");
        //mpv_set_option_string(m_Handle, "user-agent", "f2_dry_dent");
        //mpv_set_option_string(m_Handle, "user-agent", "VLC");
        mpv_set_option_string(m_Handle, "http-header-fields", "Accept: */*,Connection: close");
        mpv_set_option_string(m_Handle, "ytdl", "no");

        // Forces libmpv to clear and restart demuxer queues entirely on a seek
        //mpv_set_option_string(m_Handle, "hr-seek", "yes"); // High-precision exact seek
        //mpv_set_option_string(m_Handle, "demuxer-dont-buffer-seeking", "yes");
        mpv_set_option_string(m_Handle, "sub-clear-on-seek", "yes");

        // Let FFmpeg repair short-lived HTTP interruptions and discard packets
        // already marked as corrupt. If a repeat-one live source ultimately
        // ends/fails, MeowTV resolves that logical source again before replay.
        mpv_set_option_string(
            m_Handle,
            "demuxer-lavf-o",
            "fflags=+discardcorrupt,reconnect=1,reconnect_streamed=1,"
            "reconnect_on_network_error=1,reconnect_delay_max=1");

        // The libmpv render API supplies frames to an application-owned OpenGL
        // framebuffer. mpv's OSC and native input are disabled because MeowTV
        // draws and handles the complete controller through Dear ImGui.
        mpv_set_option_string(m_Handle, "vo", "libmpv");
        mpv_set_option_string(m_Handle, "osc", "no");
        mpv_set_option_string(m_Handle, "input-default-bindings", "no");
        mpv_set_option_string(m_Handle, "input-cursor", "no");
        mpv_set_option_string(m_Handle, "force-window", "no");
        mpv_set_option_string(m_Handle, "keep-open", "yes");
        mpv_set_option_string(m_Handle, "idle", "yes");

        //mpv_set_option_string(m_Handle, "hwdec", "auto-safe");
        //mpv_set_option_string(m_Handle, "hwdec", "auto");

        mpv_request_log_messages(m_Handle, "warn");
    }

    MPVPlayer::~MPVPlayer()
    {
        Shutdown();
    }

    bool MPVPlayer::Initialize()
    {
        if (m_Initialized)
            return true;

        if (!m_Handle)
            return false;

        if (mpv_initialize(m_Handle) < 0)
            return false;

        if (!InitializeRenderContext())
        {
            m_Settings.Bind(nullptr);
            m_Tracks.Bind(nullptr);
            m_SourceController.Bind(nullptr);
            mpv_terminate_destroy(m_Handle);
            m_Handle = nullptr;
            return false;
        }

        ObserveProperties();

        m_Initialized = true;
        m_RenderRequested.store(true, std::memory_order_release);
        return true;
    }

    void MPVPlayer::Shutdown()
    {
        if (m_RenderContext)
        {
            mpv_render_context_set_update_callback(m_RenderContext, nullptr, nullptr);
            mpv_render_context_free(m_RenderContext);
            m_RenderContext = nullptr;
        }

        m_RenderTarget.Destroy();

        m_Tracks.Reset();
        m_Settings.ResetObservedState();
        m_PlaybackState.Reset();
        m_SourceController.Reset();

        if (m_Handle)
        {
            m_Settings.Bind(nullptr);
            m_Tracks.Bind(nullptr);
            m_SourceController.Bind(nullptr);
            mpv_terminate_destroy(m_Handle);
            m_Handle = nullptr;
        }

        m_Initialized = false;
        m_RenderRequested.store(false, std::memory_order_release);
    }

    bool MPVPlayer::InitializeRenderContext()
    {
        if (!m_Handle)
            return false;

        mpv_opengl_init_params openGlParameters{};
        openGlParameters.get_proc_address = &MPVPlayer::GetOpenGLProcAddress;
        openGlParameters.get_proc_address_ctx = nullptr;

        mpv_render_param parameters[]
        {
            {
                MPV_RENDER_PARAM_API_TYPE,
                const_cast<char*>(MPV_RENDER_API_TYPE_OPENGL)
            },
            {
                MPV_RENDER_PARAM_OPENGL_INIT_PARAMS,
                &openGlParameters
            },
            {
                MPV_RENDER_PARAM_INVALID,
                nullptr
            }
        };

        if (mpv_render_context_create(&m_RenderContext, m_Handle, parameters) < 0)
        {
            m_RenderContext = nullptr;
            return false;
        }

        mpv_render_context_set_update_callback(
            m_RenderContext,
            &MPVPlayer::OnRenderUpdate,
            this);

        return true;
    }

    void MPVPlayer::ObserveProperties()
    {
        mpv_observe_property(m_Handle, 1, "track-list", MPV_FORMAT_NODE);
        mpv_observe_property(m_Handle, 2, "pause", MPV_FORMAT_FLAG);
        mpv_observe_property(m_Handle, 3, "paused-for-cache", MPV_FORMAT_FLAG);
        mpv_observe_property(m_Handle, 4, "time-pos", MPV_FORMAT_DOUBLE);
        mpv_observe_property(m_Handle, 5, "duration", MPV_FORMAT_DOUBLE);
        mpv_observe_property(m_Handle, 6, "seekable", MPV_FORMAT_FLAG);
        mpv_observe_property(m_Handle, 7, "volume", MPV_FORMAT_DOUBLE);
        mpv_observe_property(m_Handle, 8, "mute", MPV_FORMAT_FLAG);
        mpv_observe_property(m_Handle, 9, "video-out-params", MPV_FORMAT_NODE);
    }

    bool MPVPlayer::Play(PlaybackSource source)
    {
        if ((!m_Initialized && !Initialize()) || source.Url.empty())
            return false;

        // A new explicit Play request must never inherit
        // the paused state from the previous media.
        int pause = 0;
        if (mpv_set_property(m_Handle, "pause", MPV_FORMAT_FLAG, &pause) >= 0)
            m_PlaybackState.OnPlayUnpaused();

        if (!m_SourceController.Play(std::move(source)))
            return false;

        m_PlaybackState.OnLoadSubmitted();
        m_Tracks.ClearTracks();
        m_RenderRequested.store(true, std::memory_order_release);
        return true;
    }

    bool MPVPlayer::Replay(PlaybackSource source)
    {
        if (!m_Initialized)
            return false;

        if (m_SourceController.Replay(std::move(source)))
        {
            m_PlaybackState.OnLoadSubmitted();
            m_Tracks.ClearTracks();
            m_RenderRequested.store(true, std::memory_order_release);
            return true;
        }

        if (m_SourceController.IsRepeatOne())
            m_PlaybackState.SetOpening();
        else
            m_PlaybackState.SetError();

        return false;
    }

    void MPVPlayer::Stop()
    {
        if (!m_Initialized)
            return;

        const char* command[]{ "stop", nullptr };
        mpv_command(m_Handle, command);

        m_PlaybackState.OnStopCommand();
        m_SourceController.Reset();
        m_Tracks.Reset();
        m_RenderRequested.store(true, std::memory_order_release);
        m_RenderTarget.MarkDirty();
    }

    void MPVPlayer::Pause()
    {
        if (!m_Initialized)
            return;

        int pause = 1;
        if (mpv_set_property(m_Handle, "pause", MPV_FORMAT_FLAG, &pause) >= 0)
            m_PlaybackState.OnPauseCommand(true);
    }

    void MPVPlayer::Resume()
    {
        if (!m_Initialized)
            return;

        int pause = 0;
        if (mpv_set_property(m_Handle, "pause", MPV_FORMAT_FLAG, &pause) >= 0)
            m_PlaybackState.OnPauseCommand(false);
    }

    void MPVPlayer::Update()
    {
        if (!m_Initialized)
            return;

        while (true)
        {
            mpv_event* event = mpv_wait_event(m_Handle, 0.0);
            if (!event || event->event_id == MPV_EVENT_NONE)
                break;

            HandleEvent(*event);
        }

        m_SourceController.Update();
    }

    void MPVPlayer::HandleEvent(const mpv_event& event)
    {
        switch (event.event_id)
        {
        case MPV_EVENT_START_FILE:
            m_PlaybackState.OnFileStart();
            m_Tracks.Reset();
            break;

        case MPV_EVENT_FILE_LOADED:
            m_PlaybackState.OnFileLoaded();
            m_SourceController.OnFileLoaded();
            break;

        case MPV_EVENT_SEEK:
            m_PlaybackState.OnSeek();
            m_RenderTarget.Clear();
            m_RenderTarget.MarkDirty();
            m_RenderRequested.store(true, std::memory_order_release);
            break;

        case MPV_EVENT_PROPERTY_CHANGE:
            if (const auto* property =
                static_cast<const mpv_event_property*>(event.data))
            {
                HandlePropertyChange(*property);
            }
            break;

        case MPV_EVENT_PLAYBACK_RESTART:
            m_RenderTarget.MarkDirty();
            m_RenderRequested.store(true, std::memory_order_release);
            m_PlaybackState.OnPlaybackRestart();
            break;

        case MPV_EVENT_END_FILE:
            HandleEndFile(
                static_cast<const mpv_event_end_file*>(event.data));
            break;

        case MPV_EVENT_LOG_MESSAGE:
        {
            const auto* log =
                static_cast<const mpv_event_log_message*>(event.data);

            if (log && log->text)
            {
                std::cerr
                    << "[mpv:"
                    << (log->prefix ? log->prefix : "log")
                    << "] "
                    << log->text;
            }
            break;
        }

        case MPV_EVENT_SHUTDOWN:
            m_PlaybackState.OnShutdownEvent();
            break;

        default:
            break;
        }
    }

    void MPVPlayer::HandlePropertyChange(const mpv_event_property& property)
    {
        if (!property.name)
            return;

        const std::string_view name(property.name);

        if (name == "track-list")
        {
            if (property.format == MPV_FORMAT_NODE && property.data)
            {
                m_Tracks.Refresh(*static_cast<const mpv_node*>(property.data));
            }
            else
            {
                m_Tracks.ClearTracks();
            }
        }
        else if (name == "pause")
        {
            m_PlaybackState.OnPauseChanged(
                property.format == MPV_FORMAT_FLAG &&
                property.data &&
                *static_cast<const int*>(property.data) != 0);
        }
        else if (name == "paused-for-cache")
        {
            m_PlaybackState.OnPausedForCacheChanged(
                property.format == MPV_FORMAT_FLAG &&
                property.data &&
                *static_cast<const int*>(property.data) != 0);
        }
        else if (name == "time-pos")
        {
            m_PlaybackState.OnPositionChanged(
                property.format == MPV_FORMAT_DOUBLE && property.data
                ? *static_cast<const double*>(property.data)
                : 0.0);
        }
        else if (name == "duration")
        {
            m_PlaybackState.OnDurationChanged(
                property.format == MPV_FORMAT_DOUBLE && property.data
                ? *static_cast<const double*>(property.data)
                : 0.0);
        }
        else if (name == "seekable")
        {
            m_PlaybackState.OnSeekableChanged(
                property.format == MPV_FORMAT_FLAG &&
                property.data &&
                *static_cast<const int*>(property.data) != 0);
        }
        else if (name == "volume")
        {
            m_Settings.OnVolumeChanged(
                property.format == MPV_FORMAT_DOUBLE && property.data
                ? *static_cast<const double*>(property.data)
                : 100.0);
        }
        else if (name == "mute")
        {
            m_Settings.OnMuteChanged(
                property.format == MPV_FORMAT_FLAG &&
                property.data &&
                *static_cast<const int*>(property.data) != 0);
        }
        else if (name == "video-out-params")
        {
            if (property.format != MPV_FORMAT_NODE || !property.data)
                return;

            const auto& parameters =
                *static_cast<const mpv_node*>(property.data);
            const std::int64_t width =
                NodeInt64(FindMapValue(parameters, "dw"), 0);
            const std::int64_t height =
                NodeInt64(FindMapValue(parameters, "dh"), 0);

            m_PlaybackState.OnVideoSizeChanged(width, height);
        }
    }

    void MPVPlayer::HandleEndFile(const mpv_event_end_file* event)
    {
        m_PlaybackState.OnEndFile();

        if (!event)
        {
            if (m_SourceController.IsRepeatOne())
                m_PlaybackState.SetOpening();
            else
                m_PlaybackState.SetEnded();

            return;
        }

        if (event->reason == MPV_END_FILE_REASON_STOP)
        {
            m_PlaybackState.SetStopped();
        }
        else if (m_SourceController.IsRepeatOne() &&
            (event->reason == MPV_END_FILE_REASON_EOF ||
             event->reason == MPV_END_FILE_REASON_ERROR))
        {
            // Repeat-one is implemented at the logical media-source level
            // rather than at mpv's resolved-URL level. This is important for
            // IPTV providers that issue short-lived tokens.
            if (m_SourceController.QueueRepeatOne())
                m_PlaybackState.SetOpening();
        }
        else if (event->reason == MPV_END_FILE_REASON_ERROR)
        {
            m_PlaybackState.SetError();
        }
        else
        {
            m_PlaybackState.SetEnded();
        }

        m_RenderTarget.MarkDirty();
    }

    void MPVPlayer::ResizeVideo(int width, int height)
    {
        if (!m_Initialized || width <= 0 || height <= 0)
            return;

        m_RenderTarget.Resize(width, height);
    }

    void MPVPlayer::RenderVideo()
    {
        if (!m_Initialized || !m_RenderContext || !m_RenderTarget.IsReady())
            return;

        const std::uint64_t updateFlags = mpv_render_context_update(m_RenderContext);

        const bool frameUpdated = (updateFlags & MPV_RENDER_UPDATE_FRAME) != 0;

        const bool requested = m_RenderRequested.exchange(false, std::memory_order_acq_rel);

        if (!frameUpdated && !requested && !m_RenderTarget.IsDirty())
            return;

        const bool renderMpvFrame =
            m_PlaybackState.FileLoaded() ||
            m_PlaybackState.State() == PlaybackState::Opening ||
            m_PlaybackState.State() == PlaybackState::Buffering;

        m_RenderTarget.Render(m_RenderContext, renderMpvFrame);
    }

    std::uintptr_t MPVPlayer::VideoTexture() const
    {
        return m_RenderTarget.Texture();
    }

    bool MPVPlayer::HasVideoTexture() const
    {
        return m_RenderTarget.IsReady();
    }

    double MPVPlayer::VideoAspectRatio() const
    {
        return m_PlaybackState.VideoAspectRatio();
    }

    PlaybackState MPVPlayer::State() const
    {
        return m_PlaybackState.State();
    }

    bool MPVPlayer::IsReady() const
    {
        return m_Initialized && m_RenderContext != nullptr;
    }

    bool MPVPlayer::IsSeekable() const
    {
        return m_Initialized && m_PlaybackState.Seekable();
    }

    double MPVPlayer::Position() const
    {
        return m_Initialized ? m_PlaybackState.Position() : 0.0;
    }

    double MPVPlayer::Duration() const
    {
        return m_Initialized ? m_PlaybackState.Duration() : 0.0;
    }

    void MPVPlayer::SeekRelative(double seconds)
    {
        if (!m_Initialized)
            return;

        // Discard the old composited frame immediately. The next render will
        // contain the video and subtitle state from the new timestamp only.
        m_RenderTarget.Clear();
        m_RenderTarget.MarkDirty();
        m_RenderRequested.store(true, std::memory_order_release);

        const std::string amount = std::to_string(seconds);
        const char* command[]
        {
            "seek",
            amount.c_str(),
            "relative+exact",
            nullptr
        };

        mpv_command_async(m_Handle, 0, command);
    }

    void MPVPlayer::SeekAbsolute(double seconds)
    {
        if (!m_Initialized)
            return;

        m_RenderTarget.Clear();
        m_RenderTarget.MarkDirty();
        m_RenderRequested.store(true, std::memory_order_release);

        const std::string amount = std::to_string(std::max(0.0, seconds));

        const char* command[]
        {
            "seek",
            amount.c_str(),
            "absolute+exact",
            nullptr
        };

        mpv_command_async(m_Handle, 0, command);
    }

    double MPVPlayer::Volume() const
    {
        return m_Initialized ? m_Settings.Volume() : 100.0;
    }

    void MPVPlayer::SetVolume(double volume)
    {
        if (m_Initialized)
            m_Settings.SetVolume(volume);
    }

    bool MPVPlayer::IsMuted() const
    {
        return m_Initialized && m_Settings.IsMuted();
    }

    void MPVPlayer::SetMuted(bool muted)
    {
        if (m_Initialized)
            m_Settings.SetMuted(muted);
    }

    double MPVPlayer::Speed() const
    {
        return m_Initialized ? m_Settings.Speed() : 1.0;
    }

    void MPVPlayer::SetSpeed(double speed)
    {
        if (m_Initialized)
            m_Settings.SetSpeed(speed);
    }

    double MPVPlayer::SubtitleFontSize() const
    {
        return m_Initialized ? m_Settings.SubtitleFontSize() : 38.0;
    }

    void MPVPlayer::SetSubtitleFontSize(double size)
    {
        if (m_Initialized)
            m_Settings.SetSubtitleFontSize(size);
    }

    double MPVPlayer::SubtitleDelay() const
    {
        return m_Initialized ? m_Settings.SubtitleDelay() : 0.0;
    }

    void MPVPlayer::SetSubtitleDelay(double seconds)
    {
        if (m_Initialized)
            m_Settings.SetSubtitleDelay(seconds);
    }

    double MPVPlayer::SubtitlePosition() const
    {
        return m_Initialized ? m_Settings.SubtitlePosition() : 100.0;
    }

    void MPVPlayer::SetSubtitlePosition(double position)
    {
        if (m_Initialized)
            m_Settings.SetSubtitlePosition(position);
    }

    void MPVPlayer::ResetSubtitleCustomization()
    {
        if (m_Initialized)
            m_Settings.ResetSubtitleCustomization();
    }

    std::string MPVPlayer::AspectRatio() const
    {
        return m_Settings.AspectRatio();
    }

    void MPVPlayer::SetAspectRatio(std::string_view ratio)
    {
        if (m_Initialized)
            m_Settings.SetAspectRatio(ratio);
    }

    double MPVPlayer::VideoScale() const
    {
        return m_Initialized ? m_Settings.VideoScale() : 100.0;
    }

    void MPVPlayer::SetVideoScale(double percent)
    {
        if (m_Initialized)
            m_Settings.SetVideoScale(percent);
    }

    void MPVPlayer::ResetVideoSize()
    {
        if (m_Initialized)
            m_Settings.ResetVideoSize();
    }

    const std::vector<PlayerTrack>& MPVPlayer::AudioTracks() const
    {
        return m_Tracks.AudioTracks();
    }

    const std::vector<PlayerTrack>& MPVPlayer::SubtitleTracks() const
    {
        return m_Tracks.SubtitleTracks();
    }

    void MPVPlayer::SelectAudioTrack(std::int64_t id)
    {
        if (m_Initialized)
            m_Tracks.SelectAudioTrack(id);
    }

    void MPVPlayer::SelectSubtitleTrack(std::int64_t id)
    {
        if (m_Initialized)
            m_Tracks.SelectSubtitleTrack(id);
    }

    bool MPVPlayer::AddSubtitleFile(std::string_view path, bool select)
    {
        if (!m_Initialized || !m_PlaybackState.FileLoaded() || path.empty())
            return false;

        return m_Tracks.AddSubtitleFile(path, select);
    }

    void MPVPlayer::OnRenderUpdate(void* context)
    {
        if (auto* player = static_cast<MPVPlayer*>(context))
            player->m_RenderRequested.store(true, std::memory_order_release);
    }

    void* MPVPlayer::GetOpenGLProcAddress(void*, const char* name)
    {
        return OpenGL::ResolveProcAddress(name);
    }
}
