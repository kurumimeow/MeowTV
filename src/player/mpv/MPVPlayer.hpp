#pragma once
#include "../IPlayer.hpp"
#include "MPVPlaybackSettings.hpp"
#include "MPVPlaybackStateTracker.hpp"
#include "MPVRenderTarget.hpp"
#include "MPVTrackManager.hpp"
#include "MPVSourceController.hpp"
#include <mpv/client.h>
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace MeowTV
{
    class MPVPlayer final : public IPlayer
    {
    public:
        MPVPlayer();
        ~MPVPlayer() override;

        bool Initialize() override;
        void Shutdown() override;

        bool Play(PlaybackSource source) override;
        bool Replay(PlaybackSource source) override;
        void Stop() override;
        void Pause() override;
        void Resume() override;
        void Update() override;

        void ResizeVideo(int width, int height) override;
        void RenderVideo() override;
        std::uintptr_t VideoTexture() const override;
        bool HasVideoTexture() const override;
        double VideoAspectRatio() const override;

        PlaybackState State() const override;
        bool IsReady() const override;
        bool IsSeekable() const override;

        double Position() const override;
        double Duration() const override;
        void SeekRelative(double seconds) override;
        void SeekAbsolute(double seconds) override;

        double Volume() const override;
        void SetVolume(double volume) override;
        bool IsMuted() const override;
        void SetMuted(bool muted) override;

        double Speed() const override;
        void SetSpeed(double speed) override;

        double SubtitleFontSize() const override;
        void SetSubtitleFontSize(double size) override;
        double SubtitleDelay() const override;
        void SetSubtitleDelay(double seconds) override;
        double SubtitlePosition() const override;
        void SetSubtitlePosition(double position) override;
        void ResetSubtitleCustomization() override;

        std::string AspectRatio() const override;
        void SetAspectRatio(std::string_view ratio) override;

        double VideoScale() const override;
        void SetVideoScale(double percent) override;
        void ResetVideoSize() override;

        const std::vector<PlayerTrack>& AudioTracks() const override;
        const std::vector<PlayerTrack>& SubtitleTracks() const override;
        void SelectAudioTrack(std::int64_t id) override;
        void SelectSubtitleTrack(std::int64_t id) override;
        bool AddSubtitleFile(std::string_view path, bool select = true) override;

    private:
        void ConfigureMpv();
        bool InitializeRenderContext();
        void ObserveProperties();

        void HandleEvent(const mpv_event& event);
        void HandlePropertyChange(const mpv_event_property& property);
        void HandleEndFile(const mpv_event_end_file* event);

        static void OnRenderUpdate(void* context);
        static void* GetOpenGLProcAddress(void* context, const char* name);

    private:
        mpv_handle* m_Handle{};
        mpv_render_context* m_RenderContext{};

        MPVRenderTarget m_RenderTarget;
        MPVPlaybackSettings m_Settings;
        MPVTrackManager m_Tracks;
        MPVPlaybackStateTracker m_PlaybackState;
        MPVSourceController m_SourceController;
        std::atomic_bool m_RenderRequested{ true };

        bool m_Initialized = false;
    };
}
