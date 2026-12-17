#pragma once
#include <mpv/client.h>
#include <string>
#include <string_view>

namespace MeowTV
{
    // Non-owning wrapper around mpv properties exposed through MeowTV's
    // playback settings UI. MPVPlayer owns the mpv_handle lifetime.
    class MPVPlaybackSettings final
    {
    public:
        void Bind(mpv_handle* handle);
        void ResetObservedState();

        double Volume() const;
        void SetVolume(double volume);
        bool IsMuted() const;
        void SetMuted(bool muted);

        double Speed() const;
        void SetSpeed(double speed);

        double SubtitleFontSize() const;
        void SetSubtitleFontSize(double size);
        double SubtitleDelay() const;
        void SetSubtitleDelay(double seconds);
        double SubtitlePosition() const;
        void SetSubtitlePosition(double position);
        void ResetSubtitleCustomization();

        const std::string& AspectRatio() const;
        void SetAspectRatio(std::string_view ratio);

        double VideoScale() const;
        void SetVideoScale(double percent);
        void ResetVideoSize();

        void OnVolumeChanged(double mpvVolume);
        void OnMuteChanged(bool muted);

    private:
        double GetDoubleProperty(const char* name, double fallback) const;

    private:
        mpv_handle* m_Handle{};
        double m_MpvVolume = 100.0;
        bool m_Muted = false;
        std::string m_AspectRatio = "Default";
    };
}
