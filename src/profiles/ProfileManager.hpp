#pragma once
#include "Profile.hpp"
#include <memory>
#include <vector>
#include <filesystem>
#include <string_view>
#include <nlohmann/json_fwd.hpp>

namespace MeowTV
{
    template<typename T>
    concept ProfileObject = std::derived_from<T, Profile>;

    class ProfileManager
    {
    public:
        template<ProfileObject T>
        T& Create()
        {
            auto profile = std::make_unique<T>();

            auto& ref = *profile;

            m_Profiles.emplace_back(std::move(profile));

            return ref;
        }

        void Add(std::unique_ptr<Profile> profile);

        Profile* Find(std::string_view id);
        const Profile* Find(std::string_view id) const;

        void Remove(const Profile& profile);
        void Clear();

        void Load();
        void Save() const;

        const std::vector<std::unique_ptr<Profile>>& Profiles() const;

    private:
        static std::filesystem::path GetProfilesPath();
        static std::unique_ptr<Profile> CreateProfile(std::string_view type);
        static nlohmann::json SerializeProfile(const Profile& profile);
        static void DeserializeProfile(Profile& profile, const nlohmann::json& value);

    private:
        std::vector<std::unique_ptr<Profile>> m_Profiles;
    };
}