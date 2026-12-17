#include "ProfileManager.hpp"
#include "../utils/Guid.hpp"
#include <Windows.h>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <unordered_set>

namespace MeowTV
{
    void ProfileManager::Add(std::unique_ptr<Profile> profile)
    {
        if (!profile)
            return;

        if (profile->Id.empty())
            profile->Id = Guid::New();

        m_Profiles.emplace_back(std::move(profile));
    }

    Profile* ProfileManager::Find(std::string_view id)
    {
        for (auto& profile : m_Profiles)
        {
            if (profile && profile->Id == id)
                return profile.get();
        }

        return nullptr;
    }

    const Profile* ProfileManager::Find(std::string_view id) const
    {
        for (const auto& profile : m_Profiles)
        {
            if (profile && profile->Id == id)
                return profile.get();
        }

        return nullptr;
    }

    void ProfileManager::Remove(const Profile& profile)
    {
        std::erase_if(m_Profiles,
            [&](const auto& p)
            {
                return p.get() == &profile;
            });
    }

    void ProfileManager::Clear()
    {
        m_Profiles.clear();
    }

    void ProfileManager::Load()
    {
        const auto path = GetProfilesPath();

        std::ifstream file(path, std::ios::binary);

        // profiles.json does not exist on the first launch.
        if (!file)
        {
            m_Profiles.clear();
            return;
        }

        const auto root = nlohmann::json::parse(file, nullptr, false);

        if (root.is_discarded() || !root.is_object())
        {
            std::cout
                << "Failed to parse profiles file: "
                << path.string()
                << '\n';

            return;
        }

        const auto profilesIt = root.find("profiles");

        if (profilesIt == root.end() || !profilesIt->is_array())
        {
            std::cout << "Profiles file does not contain a valid profiles array\n";

            return;
        }

        std::vector<std::unique_ptr<Profile>> loadedProfiles;
        std::unordered_set<std::string> loadedIds;

        for (const auto& value : *profilesIt)
        {
            if (!value.is_object())
                continue;

            try
            {
                const auto type = value.value("type", std::string{});

                auto profile = CreateProfile(type);

                // Unknown provider type.
                if (!profile)
                    continue;

                DeserializeProfile(*profile, value);

                // Generate a new ID when the saved ID is
                // missing or already belongs to another loaded profile.
                if (profile->Id.empty() || loadedIds.contains(profile->Id))
                {
                    do
                    {
                        profile->Id = Guid::New();
                    }
                    while (profile->Id.empty() || loadedIds.contains(profile->Id));
                }

                loadedIds.emplace(profile->Id);

                profile->Dirty = false;

                loadedProfiles.emplace_back(std::move(profile));
            }
            catch (const nlohmann::json::exception& exception)
            {
                std::cout
                    << "Failed to load a profile: "
                    << exception.what()
                    << '\n';
            }
            catch (const std::exception& exception)
            {
                std::cout
                    << "Failed to load a profile: "
                    << exception.what()
                    << '\n';
            }
        }

        // Replace the current list only after the file was parsed successfully.
        m_Profiles = std::move(loadedProfiles);

        std::cout
            << "Loaded "
            << m_Profiles.size()
            << " profiles from "
            << path.string()
            << '\n';
    }

    void ProfileManager::Save() const
    {
        const auto path = GetProfilesPath();

        std::error_code error;

        std::filesystem::create_directories(path.parent_path(),
            error);

        if (error)
        {
            std::cout
                << "Failed to create profiles directory: "
                << error.message()
                << '\n';

            return;
        }

        nlohmann::json profiles = nlohmann::json::array();

        for (const auto& profile : m_Profiles)
        {
            if (!profile)
                continue;

            profiles.push_back(SerializeProfile(*profile));
        }

        const nlohmann::json root = {
            { "version", 1 },
            { "profiles", std::move(profiles) }};

        /*
         * Write to a temporary file first so the real
         * file is not left half-written if saving fails.
         */
        auto temporaryPath = path;
        temporaryPath += ".tmp";

        {
            std::ofstream output(temporaryPath, std::ios::binary | std::ios::trunc);

            if (!output)
            {
                std::cout
                    << "Failed to open profiles file: "
                    << temporaryPath.string()
                    << '\n';

                return;
            }

            output << root.dump(4);
            output.flush();

            if (!output)
            {
                std::cout
                    << "Failed to write profiles file: "
                    << temporaryPath.string()
                    << '\n';

                return;
            }
        }

        // Atomically replace the existing profiles file.
        if (!MoveFileExW(temporaryPath.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        {
            const auto windowsError = GetLastError();

            std::filesystem::remove(temporaryPath, error);

            std::cout
                << "Failed to replace profiles file: "
                << path.string()
                << ", Windows error: "
                << windowsError
                << '\n';
        }
    }

    const std::vector<std::unique_ptr<Profile>>& ProfileManager::Profiles() const
    {
        return m_Profiles;
    }

    std::filesystem::path ProfileManager::GetProfilesPath()
    {
        char* localAppData = nullptr;
        std::size_t length = 0;

        const auto result = _dupenv_s(&localAppData, &length, "LOCALAPPDATA");

        if (result == 0 && localAppData && localAppData[0] != '\0')
        {
            const auto path = std::filesystem::path(localAppData) / "MeowTV" / "profiles.json";

            std::free(localAppData);

            return path;
        }

        std::free(localAppData);

        return std::filesystem::current_path() / "profiles.json";
    }

    std::unique_ptr<Profile> ProfileManager::CreateProfile(std::string_view type)
    {
        if (type == "m3u")
        {
            return std::make_unique<M3UProfile>();
        }

        if (type == "xtream")
        {
            return std::make_unique<XtreamProfile>();
        }

        if (type == "mag")
        {
            return std::make_unique<MAGProfile>();
        }

        return {};
    }

    nlohmann::json ProfileManager::SerializeProfile(const Profile& profile)
    {
        nlohmann::json value = {
            { "id", profile.Id },
            { "name", profile.Name }};

        switch (profile.Type())
        {
        case ProviderType::M3U:
        {
            const auto& m3u = static_cast<const M3UProfile&>(profile);

            value["type"] = "m3u";
            value["url"] = m3u.Url;

            break;
        }

        case ProviderType::Xtream:
        {
            const auto& xtream = static_cast<const XtreamProfile&>(profile);

            value["type"] = "xtream";
            value["server"] = xtream.Server;
            value["username"] = xtream.Username;
            value["password"] = xtream.Password;

            break;
        }

        case ProviderType::MAG:
        {
            const auto& mag = static_cast<const MAGProfile&>(profile);

            value["type"] = "mag";
            value["portal"] = mag.Portal;
            value["mac_address"] = mag.MacAddress;
            value["serial_number"] = mag.SerialNumber;
            value["device_id"] = mag.DeviceId;
            value["device_id2"] = mag.DeviceId2;
            value["signature"] = mag.Signature;

            break;
        }
        }

        return value;
    }

    void ProfileManager::DeserializeProfile(Profile& profile, const nlohmann::json& value)
    {
        profile.Id = value.value("id", std::string{});
        profile.Name = value.value("name", std::string{});
        profile.Dirty = false;

        switch (profile.Type())
        {
        case ProviderType::M3U:
        {
            auto& m3u = static_cast<M3UProfile&>(profile);
            m3u.Url = value.value("url", std::string{});

            break;
        }

        case ProviderType::Xtream:
        {
            auto& xtream = static_cast<XtreamProfile&>(profile);
            xtream.Server = value.value("server", std::string{});
            xtream.Username = value.value("username", std::string{});
            xtream.Password = value.value("password", std::string{});

            break;
        }

        case ProviderType::MAG:
        {
            auto& mag = static_cast<MAGProfile&>(profile);
            mag.Portal = value.value("portal", std::string{});
            mag.MacAddress = value.value("mac_address", std::string{});
            mag.SerialNumber = value.value("serial_number", std::string{});
            mag.DeviceId = value.value("device_id", std::string{});
            mag.DeviceId2 = value.value("device_id2", std::string{});
            mag.Signature = value.value("signature", std::string{});

            break;
        }
        }
    }
}