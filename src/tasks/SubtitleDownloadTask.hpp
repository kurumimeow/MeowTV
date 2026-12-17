#pragma once
#include "IBackgroundTask.hpp"
#include "../subtitles/ISubtitleProvider.hpp"
#include <functional>
#include <string>
#include <vector>

namespace MeowTV
{
    class SubtitleDownloadTask final : public IBackgroundTask
    {
    public:
        using Completion = std::function<void(bool, std::vector<std::string>, std::string)>;

        SubtitleDownloadTask(ISubtitleProvider& provider, OnlineSubtitleResult subtitle, Completion completion);

        void Execute() override;
        void Complete() override;

    private:
        ISubtitleProvider& m_Provider;
        OnlineSubtitleResult m_Subtitle;
        Completion m_Completion;

        std::vector<std::string> m_Paths;
        std::string m_Error;
        bool m_Success = false;
    };
}
