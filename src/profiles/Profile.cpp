#include "Profile.hpp"
#include "../providers/m3u/M3UProvider.hpp"
#include "../providers/xtream/XtreamProvider.hpp"
#include "../providers/mag/MAGProvider.hpp"

namespace MeowTV
{
    std::unique_ptr<IProvider> M3UProfile::CreateProvider() const
    {
        return std::make_unique<M3UProvider>(*this);
    }

    std::unique_ptr<Profile> M3UProfile::Clone() const
    {
        return std::make_unique<M3UProfile>(*this);
    }

    void M3UProfile::Copy(const Profile& other)
    {
        *this = static_cast<const M3UProfile&>(other);
    }


    std::unique_ptr<IProvider> XtreamProfile::CreateProvider() const
    {
        return std::make_unique<XtreamProvider>(*this);
    }

	std::unique_ptr<Profile> XtreamProfile::Clone() const
	{
		return std::make_unique<XtreamProfile>(*this);
	}

	void XtreamProfile::Copy(const Profile& other)
	{
		*this = static_cast<const XtreamProfile&>(other);
	}


    std::unique_ptr<IProvider> MAGProfile::CreateProvider() const
    {
        return std::make_unique<MAGProvider>(*this);
    }

	std::unique_ptr<Profile> MAGProfile::Clone() const
	{
		return std::make_unique<MAGProfile>(*this);
	}

	void MAGProfile::Copy(const Profile& other)
	{
		*this = static_cast<const MAGProfile&>(other);
	}
}