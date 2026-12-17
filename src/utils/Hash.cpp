#include "Hash.hpp"
#include <bcrypt.h>
#include <limits>
#include <string>
#include <vector>

namespace MeowTV
{
    std::string Hash::Md5(std::string_view value, bool uppercase)
    {
        return Digest(BCRYPT_MD5_ALGORITHM, value, uppercase);
    }

    std::string Hash::Sha1(std::string_view value, bool uppercase)
    {
        return Digest(BCRYPT_SHA1_ALGORITHM, value, uppercase);
    }

    std::string Hash::Sha256(std::string_view value, bool uppercase)
    {
        return Digest(BCRYPT_SHA256_ALGORITHM, value, uppercase);
    }

    std::string Hash::Digest(LPCWSTR algorithmName, std::string_view value, bool uppercase)
    {
        if (value.size() > std::numeric_limits<ULONG>::max())
        {
            return {};
        }

        BCRYPT_ALG_HANDLE algorithm{};
        BCRYPT_HASH_HANDLE hashHandle{};

        DWORD objectLength{};
        DWORD hashLength{};
        DWORD resultLength{};

        if (BCryptOpenAlgorithmProvider(&algorithm, algorithmName, nullptr, 0) < 0)
        {
            return {};
        }

        if (BCryptGetProperty(algorithm, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&objectLength), sizeof(objectLength), &resultLength, 0) < 0)
        {
            BCryptCloseAlgorithmProvider(algorithm, 0);

            return {};
        }

        if (BCryptGetProperty(algorithm, BCRYPT_HASH_LENGTH, reinterpret_cast<PUCHAR>(&hashLength), sizeof(hashLength), &resultLength, 0) < 0)
        {
            BCryptCloseAlgorithmProvider(algorithm, 0);

            return {};
        }

        std::vector<UCHAR> objectBuffer(objectLength);
        std::vector<UCHAR> hashBuffer(hashLength);

        if (BCryptCreateHash(algorithm, &hashHandle, objectBuffer.data(), objectLength, nullptr, 0, 0) < 0)
        {
            BCryptCloseAlgorithmProvider(algorithm, 0);

            return {};
        }

        const auto hashResult = BCryptHashData(hashHandle, reinterpret_cast<PUCHAR>(const_cast<char*>(value.data())), static_cast<ULONG>(value.size()), 0);

        if (hashResult < 0)
        {
            BCryptDestroyHash(hashHandle);
            BCryptCloseAlgorithmProvider(algorithm, 0);

            return {};
        }

        if (BCryptFinishHash(hashHandle, hashBuffer.data(), hashLength, 0) < 0)
        {
            BCryptDestroyHash(hashHandle);
            BCryptCloseAlgorithmProvider(algorithm, 0);

            return {};
        }

        BCryptDestroyHash(hashHandle);
        BCryptCloseAlgorithmProvider(algorithm, 0);

        constexpr std::string_view LowercaseCharacters = "0123456789abcdef";
        constexpr std::string_view UppercaseCharacters = "0123456789ABCDEF";

        const auto characters = uppercase ? UppercaseCharacters : LowercaseCharacters;

        std::string result;
        result.reserve(hashBuffer.size() * 2);

        for (const auto byte : hashBuffer)
        {
            result.push_back(characters[(byte >> 4) & 0x0F]);
            result.push_back(characters[byte & 0x0F]);
        }

        return result;
    }
}