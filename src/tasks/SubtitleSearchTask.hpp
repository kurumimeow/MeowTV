#pragma once
#include "IBackgroundTask.hpp"
#include "../subtitles/ISubtitleProvider.hpp"
#include <functional>
#include <string>
#include <vector>

namespace MeowTV
{
    class SubtitleSearchTask final : public IBackgroundTask
    {
    public:
        using Completion = std::function<void(bool, std::vector<OnlineSubtitleResult>, std::string)>;

        SubtitleSearchTask(ISubtitleProvider& provider, std::string query, Completion completion);

        void Execute() override;
        void Complete() override;

    private:
        ISubtitleProvider& m_Provider;
        std::string m_Query;
        Completion m_Completion;
        std::vector<OnlineSubtitleResult> m_Results;
        std::string m_Error;
        bool m_Success = false;
    };
}
