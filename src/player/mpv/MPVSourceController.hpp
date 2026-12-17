#pragma once
#include "../IPlayer.hpp"
#include <mpv/client.h>
#include <chrono>

namespace MeowTV
{
    class MPVSourceController
    {
    public:
        void Bind(mpv_handle* handle);
        void Reset();

        bool Play(PlaybackSource source);
        bool Replay(PlaybackSource source);
        void OnFileLoaded();

        bool IsRepeatOne() const;
        bool QueueRepeatOne();
        void Update();

    private:
        bool LoadCurrentUrl();
        void ScheduleRepeatRetry(std::chrono::milliseconds delay);

    private:
        mpv_handle* m_Handle{};
        PlaybackSource m_Source;
        bool m_RepeatPending = false;
        bool m_RepeatResolving = false;
        int m_RepeatAttempt = 0;
        std::chrono::steady_clock::time_point m_NextRepeatAttempt{};
    };
}
