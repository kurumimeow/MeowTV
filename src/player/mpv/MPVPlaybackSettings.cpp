#include "MPVPlaybackSettings.hpp"
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

namespace MeowTV
{
    void MPVPlaybackSettings::Bind(mpv_handle* handle)
    {
        m_Handle = handle;
    }

    void MPVPlaybackSettings::ResetObservedState()
    {
        m_MpvVolume = 100.0;
        m_Muted = false;
    }

    double MPVPlaybackSettings::Volume() const
    {
        // mpv applies its software volume using a cubic curve:
        // gain = pow(volume / 100, 3). Convert that back to a linear
        // percentage for MeowTV's UI so 50% behaves like roughly half gain.
        const double mpvVolume = std::clamp(m_MpvVolume, 0.0, 100.0);
        const double normalized = mpvVolume / 100.0;
        return normalized * normalized * normalized * 100.0;
    }

    void MPVPlaybackSettings::SetVolume(double volume)
    {
        if (!m_Handle)
            return;

        // Invert mpv's cubic software-volume curve. The public IPlayer
        // interface therefore exposes an intuitive linear 0-100 percentage.
        volume = std::clamp(volume, 0.0, 100.0);
        double mpvVolume = std::cbrt(volume / 100.0) * 100.0;

        if (mpv_set_property(
            m_Handle,
            "volume",
            MPV_FORMAT_DOUBLE,
            &mpvVolume) >= 0)
        {
            m_MpvVolume = mpvVolume;
        }
    }

    bool MPVPlaybackSettings::IsMuted() const
    {
        return m_Muted;
    }

    void MPVPlaybackSettings::SetMuted(bool muted)
    {
        if (!m_Handle)
            return;

        int flag = muted ? 1 : 0;
        if (mpv_set_property(m_Handle, "mute", MPV_FORMAT_FLAG, &flag) >= 0)
            m_Muted = muted;
    }

    double MPVPlaybackSettings::Speed() const
    {
        return GetDoubleProperty("speed", 1.0);
    }

    void MPVPlaybackSettings::SetSpeed(double speed)
    {
        if (!m_Handle)
            return;

        speed = std::clamp(speed, 0.25, 4.0);
        mpv_set_property(m_Handle, "speed", MPV_FORMAT_DOUBLE, &speed);
    }

    double MPVPlaybackSettings::SubtitleFontSize() const
    {
        return GetDoubleProperty("sub-font-size", 38.0);
    }

    void MPVPlaybackSettings::SetSubtitleFontSize(double size)
    {
        if (!m_Handle)
            return;

        size = std::clamp(size, 16.0, 96.0);
        mpv_set_property(m_Handle, "sub-font-size", MPV_FORMAT_DOUBLE, &size);
    }

    double MPVPlaybackSettings::SubtitleDelay() const
    {
        return GetDoubleProperty("sub-delay", 0.0);
    }

    void MPVPlaybackSettings::SetSubtitleDelay(double seconds)
    {
        if (!m_Handle)
            return;

        seconds = std::clamp(seconds, -30.0, 30.0);
        mpv_set_property(m_Handle, "sub-delay", MPV_FORMAT_DOUBLE, &seconds);
    }

    double MPVPlaybackSettings::SubtitlePosition() const
    {
        return GetDoubleProperty("sub-pos", 100.0);
    }

    void MPVPlaybackSettings::SetSubtitlePosition(double position)
    {
        if (!m_Handle)
            return;

        position = std::clamp(position, 0.0, 150.0);
        mpv_set_property(m_Handle, "sub-pos", MPV_FORMAT_DOUBLE, &position);
    }

    void MPVPlaybackSettings::ResetSubtitleCustomization()
    {
        SetSubtitleFontSize(38.0);
        SetSubtitleDelay(0.0);
        SetSubtitlePosition(100.0);
    }

    const std::string& MPVPlaybackSettings::AspectRatio() const
    {
        return m_AspectRatio;
    }

    void MPVPlaybackSettings::SetAspectRatio(std::string_view ratio)
    {
        if (!m_Handle)
            return;

        std::string requested = ratio.empty() ? "Default" : std::string(ratio);
        const std::string mpvValue =
            requested == "Default" ? "no" : requested;

        if (mpv_set_property_string(
            m_Handle,
            "video-aspect-override",
            mpvValue.c_str()) >= 0)
        {
            m_AspectRatio = std::move(requested);
        }
    }

    double MPVPlaybackSettings::VideoScale() const
    {
        const double zoom = GetDoubleProperty("video-zoom", 0.0);
        return std::clamp(std::exp2(zoom) * 100.0, 50.0, 200.0);
    }

    void MPVPlaybackSettings::SetVideoScale(double percent)
    {
        if (!m_Handle)
            return;

        percent = std::clamp(percent, 50.0, 200.0);
        double zoom = std::log2(percent / 100.0);
        mpv_set_property(m_Handle, "video-zoom", MPV_FORMAT_DOUBLE, &zoom);
    }

    void MPVPlaybackSettings::ResetVideoSize()
    {
        SetVideoScale(100.0);
        SetAspectRatio("Default");
    }

    void MPVPlaybackSettings::OnVolumeChanged(double mpvVolume)
    {
        m_MpvVolume = mpvVolume;
    }

    void MPVPlaybackSettings::OnMuteChanged(bool muted)
    {
        m_Muted = muted;
    }

    double MPVPlaybackSettings::GetDoubleProperty(
        const char* name,
        double fallback) const
    {
        if (!m_Handle || !name)
            return fallback;

        double value = fallback;
        return mpv_get_property(
            m_Handle,
            name,
            MPV_FORMAT_DOUBLE,
            &value) >= 0
            ? value
            : fallback;
    }
}
