#pragma once
#include <string>
#include <string_view>
#include <Windows.h>

namespace MeowTV
{
    class Hash
    {
    public:
        static std::string Md5(std::string_view value, bool uppercase = false);
        static std::string Sha1(std::string_view value, bool uppercase = false);
        static std::string Sha256(std::string_view value, bool uppercase = false);

    private:
        static std::string Digest(LPCWSTR algorithmName, std::string_view value, bool uppercase);
    };
}