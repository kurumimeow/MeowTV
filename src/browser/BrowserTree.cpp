#include "BrowserTree.hpp"

namespace MeowTV
{
    BrowserTree::BrowserTree()
    {
        Clear();
    }

    BrowserNode* BrowserTree::Root()
    {
        return m_Root;
    }

    BrowserNode* BrowserTree::CreateNode(BrowserNode* parent, std::shared_ptr<LibraryItem> item)
    {
        auto node = std::make_unique<BrowserNode>();

        node->Parent = parent;
        node->Item = std::move(item);

        auto* ptr = node.get();

        m_Nodes.emplace_back(std::move(node));

        if (parent)
            parent->Children.emplace_back(ptr);

        InvalidateVisibility();

        return ptr;
    }

    BrowserNode* BrowserTree::FindNode(ObjectId itemId) const
    {
        for (const auto& node : m_Nodes)
        {
            if (!node || !node->Item)
                continue;

            if (node->Item->Id == itemId)
                return node.get();
        }

        return nullptr;
    }

    const std::vector<std::unique_ptr<BrowserNode>>& BrowserTree::Nodes() const
    {
        return m_Nodes;
    }

    const std::vector<BrowserTree::VisibleRow>& BrowserTree::VisibleRows() const
    {
        if (!m_VisibleRowsDirty)
            return m_VisibleRows;

        // clear() keeps the vector capacity, so after
        // expanding a huge MAG category we don't allocate
        // the entire visible-list storage every frame.
        m_VisibleRows.clear();

        for (auto* child : m_Root->Children)
        {
            CollectVisibleRows(child, 0);
        }

        m_VisibleRowsDirty = false;

        return m_VisibleRows;
    }

    void BrowserTree::CollectVisibleRows(BrowserNode* node, int depth) const
    {
        if (!node || node->IsFiltered() || !node->Item)
        {
            return;
        }

        m_VisibleRows.push_back({node, depth});

        if (!node->IsExpanded())
            return;

        for (auto* child : node->Children)
        {
            CollectVisibleRows(child, depth + 1);
        }
    }

    void BrowserTree::InvalidateVisibility()
    {
        m_VisibleRowsDirty = true;
    }

    void BrowserTree::Clear()
    {
        m_Nodes.clear();
        m_VisibleRows.clear();

        auto root = std::make_unique<BrowserNode>();

        root->Expand();

        m_Root = root.get();

        m_Nodes.emplace_back(std::move(root));

        InvalidateVisibility();
    }

    BrowserTree::RetiredData BrowserTree::Detach()
    {
        RetiredData previous;
        previous.Nodes = std::move(m_Nodes);
        previous.VisibleRows = std::move(m_VisibleRows);

        m_Root = nullptr;
        Clear();

        return previous;
    }
}