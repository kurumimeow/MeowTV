#include "Command.hpp"
#include "../app/Application.hpp"

namespace MeowTV
{
    Command::Command(Application& app) :
        m_App(app)
    {
    }

    void Command::RefreshAsync()
    {
        m_App.RefreshAsync();
    }

    void Command::LoadEPGAsync()
    {
        m_App.LoadGuideEPGAsync();
    }

    void Command::Play()
    {
        m_App.PlayAsync();
    }

    void Command::Replay()
    {
        m_App.ReplayAsync();
    }

    void Command::Stop()
    {
        m_App.Player().Stop();

        m_App.Playback().Stop();
    }

    void Command::Pause()
    {
        m_App.Player().Pause();

        m_App.Playback().Pause();
    }

    void Command::Resume()
    {
        m_App.Player().Resume();

        m_App.Playback().Resume();
    }

    //void Command::AddProfile()
    //{
    //    // TODO
    //}

    //void Command::EditProfile()
    //{
    //    // TODO
    //}

    void Command::DeleteProfile()
    {
        // ProviderRefreshTask stores a reference to its provider. Removing a
        // profile/provider while a refresh is running would invalidate that
        // reference, so deletion is deferred until the current refresh ends.
        if (m_App.IsRefreshing())
            return;

        auto* profile = m_App.ProfileSelection().Selected();

        if (!profile)
            return;

        const bool deletingActivatedProfile = m_App.ProfileSelection().IsActivated(profile);

        // Only clear browser/playback when the profile being deleted actually
        // owns the current workspace. Deleting another selected profile must
        // not interrupt the active profile.
        if (deletingActivatedProfile)
        {
            m_App.ClearWorkspaceAsync();
            m_App.ProfileSelection().Activate(nullptr);
        }

        // Providers keep references to their Profile objects, so destroy the
        // provider before erasing the Profile itself.
        m_App.Providers().Remove(*profile);

        // Do not leave ProfileModel pointing at the Profile being destroyed.
        m_App.ProfileSelection().Select(nullptr);

        m_App.Profiles().Remove(*profile);

        // Persist the deletion immediately instead of waiting for shutdown.
        m_App.Profiles().Save();
    }

    void Command::LoadChildrenAsync()
    {
        m_App.LoadChildrenAsync();
    }

    void Command::LoadSelectedDetailsAsync()
    {
        m_App.LoadSelectedDetailsAsync();
    }
}