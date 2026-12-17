#pragma once
#include "../providers/base/IProvider.hpp"
#include <memory>
#include <string>
#include <unordered_map>

namespace MeowTV
{
    class Profile;

    class ProviderManager
    {
    public:
        IProvider* Get(const Profile& profile);
        void Remove(const Profile& profile);
        void Clear();

    private:
        std::unordered_map<std::string, std::unique_ptr<IProvider>> m_Providers;
    };
}