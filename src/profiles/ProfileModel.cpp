#include "ProfileModel.hpp"

namespace MeowTV
{
    Profile* ProfileModel::Selected() const
    {
        return m_Selected;
    }

    void ProfileModel::Select(Profile* profile)
    {
        m_Selected = profile;
    }

    bool ProfileModel::IsSelected(const Profile* profile) const
    {
        return m_Selected == profile;
    }

    Profile* ProfileModel::Activated() const
    {
        return m_Activated;
    }

    void ProfileModel::Activate(Profile* profile)
    {
        m_Activated = profile;
    }

    bool ProfileModel::IsActivated(const Profile* profile) const
    {
        return m_Activated == profile;
    }
}