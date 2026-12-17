#pragma once

namespace MeowTV
{
    class Application;

    class Command
    {
    public:
        explicit Command(Application& app);

        void RefreshAsync();
        void LoadEPGAsync();

        void Play();
        void Replay();
        void Stop();
        void Pause();
        void Resume();

        //void AddProfile();
        //void EditProfile();
        void DeleteProfile();

        void LoadChildrenAsync();
        void LoadSelectedDetailsAsync();

    private:
        Application& m_App;
    };
}
