#pragma once

namespace MeowTV
{
    class BrowserTree;
    class BrowserNode;

    class BrowserModel
    {
    public:
        explicit BrowserModel(BrowserTree& tree);
        
        BrowserNode* Selected() const;
        void Select(BrowserNode* node);
        bool IsSelected(const BrowserNode* node) const;
        bool HasSelection() const;

        void SelectNext();
        void SelectPrevious();

        void SelectParent();

        void ExpandSelected();
        void CollapseSelected();
        void ToggleExpanded();

    private:
        BrowserTree& m_Tree;
        BrowserNode* m_Selected{};
    };
}