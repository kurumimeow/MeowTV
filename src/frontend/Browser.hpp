#pragma once

namespace MeowTV
{
    class Application;
    class BrowserNode;

    namespace Views
    {
        class Browser final
        {
        public:
            explicit Browser(Application& app);

            void Draw();

        private:
            static constexpr float RowHeight = 38.0f;
            static constexpr float RowSpacing = 5.0f;
            static constexpr float ItemHeight = RowHeight + RowSpacing;

            bool DrawRows();
            void DrawRow(BrowserNode* node, int depth);
            void DrawFolder(BrowserNode* node, int depth);
            void DrawMedia(BrowserNode* node, int depth);
            void ToggleFolder(BrowserNode* node);
            void HandleKeyboard(bool focused);

            bool IsSelectedAncestor(const BrowserNode* node) const;

            Application& m_App;
        };
    }
}
