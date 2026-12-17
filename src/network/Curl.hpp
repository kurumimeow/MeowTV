#pragma once

namespace MeowTV
{
    class Curl
    {
    public:
        Curl() = delete;
        ~Curl() = delete;

        Curl(const Curl&) = delete;
        Curl(Curl&&) = delete;

        Curl& operator=(const Curl&) = delete;
        Curl& operator=(Curl&&) = delete;

        static void Initialize();
        static void Shutdown();
        static bool Initialized();

    private:
        inline static bool s_Initialized = false;
    };
}