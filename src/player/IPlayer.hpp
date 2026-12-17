#pragma once
#include "PlaybackState.hpp"
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace MeowTV
{
    enum class RepeatMode
    {
        None,
        One
    };

    struct PlaybackSource
    {
        // ProviderPlaybackTask resolves this before the source reaches the
        // player. The player never performs provider/network resolution.
        std::string Url;

        // Used by MPVPlayer only when a logical repeat-one needs a fresh
        // provider URL. The callback submits Application::ReplayAsync() and
        // returns immediately.
        std::function<bool()> RequestReplay;

        RepeatMode Repeat = RepeatMode::None;
    };

    struct PlayerTrack
    {
        std::int64_t Id = -1;
        std::string Title;
        std::string Language;
        std::string Codec;
        bool Selected = false;
        bool LocalFile = false;
    };

    class IPlayer
    {
    public:
        virtual ~IPlayer() = default;

        // Must be called after the application's OpenGL context has been
        // created and made current.
        virtual bool Initialize() = 0;
        virtual void Shutdown() = 0;

        virtual bool Play(PlaybackSource source) = 0;
        virtual bool Replay(PlaybackSource source) = 0;
        virtual void Stop() = 0;
        virtual void Pause() = 0;
        virtual void Resume() = 0;
        virtual void Update() = 0;

        // libmpv renders into an application-owned OpenGL texture. The texture
        // can be submitted to Dear ImGui as a normal image, so it follows
        // scrolling, clipping, docking and z-order like every other widget.
        virtual void ResizeVideo(int width, int height) = 0;
        virtual void RenderVideo() = 0;
        virtual std::uintptr_t VideoTexture() const = 0;
        virtual bool HasVideoTexture() const = 0;
        virtual double VideoAspectRatio() const = 0;

        virtual PlaybackState State() const = 0;
        virtual bool IsReady() const = 0;
        virtual bool IsSeekable() const = 0;

        virtual double Position() const = 0;
        virtual double Duration() const = 0;
        virtual void SeekRelative(double seconds) = 0;
        virtual void SeekAbsolute(double seconds) = 0;

        virtual double Volume() const = 0;
        virtual void SetVolume(double volume) = 0;
        virtual bool IsMuted() const = 0;
        virtual void SetMuted(bool muted) = 0;

        virtual double Speed() const = 0;
        virtual void SetSpeed(double speed) = 0;

        // Subtitle appearance controls used by the playback settings UI.
        virtual double SubtitleFontSize() const = 0;
        virtual void SetSubtitleFontSize(double size) = 0;
        virtual double SubtitleDelay() const = 0;
        virtual void SetSubtitleDelay(double seconds) = 0;
        virtual double SubtitlePosition() const = 0;
        virtual void SetSubtitlePosition(double position) = 0;
        virtual void ResetSubtitleCustomization() = 0;

        // Video sizing controls used by the playback settings UI.
        // "Default" means use the aspect ratio reported by the stream.
        virtual std::string AspectRatio() const = 0;
        virtual void SetAspectRatio(std::string_view ratio) = 0;

        // Video size is exposed as a percentage where 100% is mpv's normal
        // fitted size. Values above 100% zoom/crop the picture and values
        // below 100% shrink it inside the player.
        virtual double VideoScale() const = 0;
        virtual void SetVideoScale(double percent) = 0;
        virtual void ResetVideoSize() = 0;

        virtual const std::vector<PlayerTrack>& AudioTracks() const = 0;
        virtual const std::vector<PlayerTrack>& SubtitleTracks() const = 0;
        virtual void SelectAudioTrack(std::int64_t id) = 0;
        virtual void SelectSubtitleTrack(std::int64_t id) = 0;
        virtual bool AddSubtitleFile(std::string_view path, bool select = true) = 0;
    };
}
