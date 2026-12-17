#pragma once
#include <memory>
#include <vector>

namespace MeowTV
{
    class LibraryItem;

    class BrowserNode
    {
    public:
        BrowserNode* Parent{};
        std::vector<BrowserNode*> Children;
        std::shared_ptr<LibraryItem> Item;

    public:
        bool IsExpanded() const;
        void Expand();
        void Collapse();
        void Toggle();
        bool IsFiltered() const;
        void SetFiltered(bool filtered);
        bool HasChildren() const;
        bool IsRoot() const;

    private:
        bool m_Expanded = false;
        bool m_Filtered = false;
    };
}