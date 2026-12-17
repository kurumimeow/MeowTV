#include "Curl.hpp"
#include <curl/curl.h>
#include <stdexcept>

namespace MeowTV
{
    void Curl::Initialize()
    {
        if (s_Initialized)
            return;

        auto result = curl_global_init(CURL_GLOBAL_DEFAULT);

        if (result != CURLE_OK)
            throw std::runtime_error(curl_easy_strerror(result));

        s_Initialized = true;
    }

    void Curl::Shutdown()
    {
        if (!s_Initialized)
            return;

        curl_global_cleanup();

        s_Initialized = false;
    }

    bool Curl::Initialized()
    {
        return s_Initialized;
    }
}