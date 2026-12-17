#include "ProviderManager.hpp"
#include "../profiles/Profile.hpp"

namespace MeowTV
{
    IProvider* ProviderManager::Get(const Profile& profile)
    {
        auto it = m_Providers.find(profile.Id);

        if (it != m_Providers.end())
            return it->second.get();

        auto provider = profile.CreateProvider();

        if (!provider)
            return nullptr;

        auto* ptr = provider.get();

        m_Providers.emplace(profile.Id, std::move(provider));

        return ptr;
    }

    void ProviderManager::Remove(const Profile& profile)
    {
        m_Providers.erase(profile.Id);
    }

    void ProviderManager::Clear()
    {
        m_Providers.clear();
    }
}