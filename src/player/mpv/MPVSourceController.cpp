#include "MPVSourceController.hpp"
#include <chrono>
#include <iostream>
#include <utility>

namespace MeowTV
{
    void MPVSourceController::Bind(mpv_handle* handle)
    {
        m_Handle = handle;
    }

    void MPVSourceController::Reset()
    {
        m_Source = {};
        m_RepeatPending = false;
        m_RepeatResolving = false;
        m_RepeatAttempt = 0;
        m_NextRepeatAttempt = {};
    }

    bool MPVSourceController::Play(PlaybackSource source)
    {
        m_Source = std::move(source);
        m_RepeatPending = false;
        m_RepeatResolving = false;
        m_RepeatAttempt = 0;
        m_NextRepeatAttempt = {};

        return LoadCurrentUrl();
    }

    bool MPVSourceController::Replay(PlaybackSource source)
    {
        m_RepeatResolving = false;
        m_Source = std::move(source);
        m_RepeatPending = false;

        if (!m_Source.Url.empty() && LoadCurrentUrl())
            return true;

        if (IsRepeatOne())
            ScheduleRepeatRetry(std::chrono::seconds(1));

        return false;
    }

    void MPVSourceController::OnFileLoaded()
    {
        m_RepeatPending = false;
        m_RepeatResolving = false;
        m_RepeatAttempt = 0;
        m_NextRepeatAttempt = {};
    }

    bool MPVSourceController::IsRepeatOne() const
    {
        return m_Source.Repeat == RepeatMode::One;
    }

    bool MPVSourceController::QueueRepeatOne()
    {
        if (!IsRepeatOne() || m_RepeatPending || m_RepeatResolving)
            return false;

        using namespace std::chrono_literals;

        // A healthy stream repeats immediately. If the newly resolved source
        // also fails before FILE_LOADED, use a tiny backoff so a dead provider
        // cannot spin create_link/loadfile continuously.
        const auto delay = m_RepeatAttempt == 0 ? 0ms : 500ms;
        ScheduleRepeatRetry(delay);
        return true;
    }

    void MPVSourceController::Update()
    {
        if (!m_RepeatPending || !IsRepeatOne() || m_RepeatResolving)
            return;

        const auto now = std::chrono::steady_clock::now();
        if (now < m_NextRepeatAttempt)
            return;

        m_RepeatPending = false;
        ++m_RepeatAttempt;

        std::cerr
            << "[mpv:repeat-one] requesting current live source (attempt "
            << m_RepeatAttempt
            << ")\n";

        if (!m_Source.RequestReplay || !m_Source.RequestReplay())
        {
            ScheduleRepeatRetry(std::chrono::seconds(1));
            return;
        }

        // ProviderPlaybackTask is resolving the fresh repeat URL on FiberPool.
        m_RepeatResolving = true;
    }

    bool MPVSourceController::LoadCurrentUrl()
    {
        if (!m_Handle || m_Source.Url.empty())
            return false;

        // MeowTV owns repeat-one at the logical source level. Native mpv
        // loop-file/loop-playlist only know about the already-resolved URL,
        // which is insufficient for tokenized IPTV sources.
        mpv_set_property_string(m_Handle, "options/loop-file", "no");
        mpv_set_property_string(m_Handle, "options/loop-playlist", "no");
        mpv_set_property_string(
            m_Handle,
            "options/keep-open",
            IsRepeatOne() ? "no" : "yes");

        const char* command[]
        {
            "loadfile",
            m_Source.Url.c_str(),
            "replace",
            nullptr
        };

        return mpv_command_async(m_Handle, 0, command) >= 0;
    }

    void MPVSourceController::ScheduleRepeatRetry(
        std::chrono::milliseconds delay)
    {
        m_RepeatPending = true;
        m_NextRepeatAttempt = std::chrono::steady_clock::now() + delay;
    }
}
