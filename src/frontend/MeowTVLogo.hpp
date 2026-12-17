#pragma once
#include "../tasks/ImageDownloadTask.hpp"

namespace MeowTV
{
    // Decodes the built-in transparent MeowTV logo once and keeps its RGBA pixels.
    const DownloadedImage& GetMeowTVLogoImage();
}
