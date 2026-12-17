#pragma once
#include "../core/Types.hpp"
#include <memory>
#include <string>

namespace MeowTV
{
    class IProvider;

    class Profile
    {
    public:
        virtual ~Profile() = default;

        std::string Id;
        std::string Name;
        bool Dirty = false;

        virtual ProviderType Type() const = 0;
        virtual std::unique_ptr<IProvider> CreateProvider() const = 0;
        virtual std::unique_ptr<Profile> Clone() const = 0;
        virtual void Copy(const Profile& other) = 0;
    };

    class M3UProfile final : public Profile
    {
    public:
        std::string Url;

        ProviderType Type() const override
        {
            return ProviderType::M3U;
        }

        std::unique_ptr<IProvider> CreateProvider() const override;
        std::unique_ptr<Profile> Clone() const override;
        void Copy(const Profile& other) override;
    };

    class XtreamProfile final : public Profile
    {
    public:
        std::string Server;
        std::string Username;
        std::string Password;

        ProviderType Type() const override
        {
            return ProviderType::Xtream;
        }

        std::unique_ptr<IProvider> CreateProvider() const override;
        std::unique_ptr<Profile> Clone() const override;
        void Copy(const Profile& other) override;
    };

    class MAGProfile final : public Profile
    {
    public:
        std::string Portal;
        std::string MacAddress;
		std::string SerialNumber;
        std::string DeviceId;
        std::string DeviceId2;
        std::string Signature;

        ProviderType Type() const override
        {
            return ProviderType::MAG;
        }

        std::unique_ptr<IProvider> CreateProvider() const override;
        std::unique_ptr<Profile> Clone() const override;
        void Copy(const Profile& other) override;
    };
}