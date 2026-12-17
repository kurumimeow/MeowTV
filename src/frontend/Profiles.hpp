#pragma once
#include "ProfileEditor.hpp"
#include <string>

namespace MeowTV
{
    class Application;
    class Profile;

    namespace Views
    {
        class Profiles final
        {
        public:
            explicit Profiles(Application& app);

            void Draw();

        private:
            void DrawToolbar();
            void DrawCreatePopup();
            void DrawList();
            void DrawProfile(Profile& profile);

            void RequestDelete(const Profile& profile);
            void DrawDeletePopup();

            Application& m_App;
            ProfileEditor m_Editor;
            std::string m_DeleteProfileId;
            bool m_DeleteOpenRequested = false;
        };
    }
}
