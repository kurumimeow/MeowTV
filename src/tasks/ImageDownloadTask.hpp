#pragma once
#include "IBackgroundTask.hpp"
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace MeowTV
{
    struct DownloadedImage
    {
        std::string Url;
        int Width = 0;
        int Height = 0;
        std::vector<std::uint8_t> Pixels;

        bool Valid() const noexcept
        {
            return Width > 0 && Height > 0 &&
                Pixels.size() == static_cast<std::size_t>(Width) *
                    static_cast<std::size_t>(Height) * 4u;
        }
    };

    // Downloads and decodes an image on a TaskSystem worker. Complete() runs
    // on the application/render thread and delivers the decoded pixels.
    class ImageDownloadTask final : public IBackgroundTask
    {
    public:
        using Completion = std::function<void(DownloadedImage)>;

        ImageDownloadTask(std::string url, Completion completion);

        void Execute() override;
        void Complete() override;

    private:
        DownloadedImage DownloadAndDecode();

        std::string m_Url;
        Completion m_Completion;
        DownloadedImage m_Result;
    };
}
