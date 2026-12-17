#pragma once
#include <memory>

namespace MeowTV
{
    class Application;
    class Profile;

    namespace Views
    {
        class ProfileEditor final
        {
        public:
            explicit ProfileEditor(Application& app);
            ~ProfileEditor();

            void Create(std::unique_ptr<Profile> profile);
            void Edit(Profile& profile);
            void Draw();

            bool IsOpen() const noexcept;

        private:
            enum class Mode
            {
                Closed,
                Create,
                Edit
            };

            void DrawFields();
            void DrawM3UFields();
            void DrawXtreamFields();
            void DrawMAGFields();

            bool Validate() const;
            void Save();
            void Close();

            Application& m_App;
            Mode m_Mode = Mode::Closed;
            Profile* m_Target = nullptr;
            std::unique_ptr<Profile> m_Profile;
            bool m_OpenRequested = false;
            bool m_ShowValidationErrors = false;
        };
    }
}
