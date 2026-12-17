#pragma once
#include <memory>
#include <vector>
#include "BrowserNode.hpp"
#include "../core/Types.hpp"
#include "../media/LibraryItem.hpp"

namespace MeowTV
{
    class BrowserTree
    {
    public:
        struct VisibleRow
        {
            BrowserNode* Node{};
            int Depth{};
        };

        struct RetiredData
        {
            std::vector<std::unique_ptr<BrowserNode>> Nodes;
            std::vector<VisibleRow> VisibleRows;
        };

    public:
        BrowserTree();
        BrowserNode* Root();
        BrowserNode* CreateNode(BrowserNode* parent, std::shared_ptr<LibraryItem> item);
        BrowserNode* FindNode(ObjectId itemId) const;
        const std::vector<std::unique_ptr<BrowserNode>>& Nodes() const;
        const std::vector<VisibleRow>& VisibleRows() const;
        void InvalidateVisibility();
        void Clear();
        RetiredData Detach();

    private:
        void CollectVisibleRows(BrowserNode* node, int depth) const;

    private:
        std::vector<std::unique_ptr<BrowserNode>> m_Nodes;
        BrowserNode* m_Root{};
        mutable bool m_VisibleRowsDirty = true;
        mutable std::vector<VisibleRow> m_VisibleRows;
    };
}