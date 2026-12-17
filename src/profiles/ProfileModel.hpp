#pragma once

namespace MeowTV
{
    class Profile;

    class ProfileModel
    {
    public:
        Profile* Selected() const;
        void Select(Profile* profile);
        bool IsSelected(const Profile* profile) const;

        Profile* Activated() const;
        void Activate(Profile* profile);
        bool IsActivated(const Profile* profile) const;

    private:
        Profile* m_Selected{};
        Profile* m_Activated{};
    };
}