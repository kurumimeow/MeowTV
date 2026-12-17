#pragma once

namespace MeowTV
{
    enum class PlaybackState
    {
        Stopped,
        Opening,
        Buffering,
        Playing,
        Paused,
        Ended,
        Error
    };
}
