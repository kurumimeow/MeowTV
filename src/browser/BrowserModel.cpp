#include "BrowserModel.hpp"
#include "BrowserNode.hpp"
#include "BrowserTree.hpp"
#include <algorithm>

namespace MeowTV
{
    BrowserModel::BrowserModel(BrowserTree& tree) :
        m_Tree(tree)
    {
        m_Selected = m_Tree.Root();
    }

    BrowserNode* BrowserModel::Selected() const
    {
        return m_Selected;
    }

    void BrowserModel::Select(BrowserNode* node)
    {
        m_Selected = node ? node : m_Tree.Root();
    }

    bool BrowserModel::IsSelected(const BrowserNode* node) const
    {
        return node == m_Selected;
    }

    bool BrowserModel::HasSelection() const
    {
        return m_Selected != nullptr;
    }

    void BrowserModel::SelectNext()
    {
        const auto& rows = m_Tree.VisibleRows();

        const auto it = std::find_if(
            rows.begin(),
            rows.end(),
            [this](const auto& row)
            {
                return row.Node == m_Selected;
            });

        if (it == rows.end())
            return;

        auto next = std::next(it);

        if (next != rows.end())
            m_Selected = next->Node;
    }

    void BrowserModel::SelectPrevious()
    {
        const auto& rows = m_Tree.VisibleRows();

        const auto it = std::find_if(
            rows.begin(),
            rows.end(),
            [this](const auto& row)
            {
                return
                    row.Node ==
                    m_Selected;
            });

        if (it == rows.end() || it == rows.begin())
        {
            return;
        }

        m_Selected = std::prev(it)->Node;
    }

    void BrowserModel::SelectParent()
    {
        if (m_Selected && m_Selected->Parent)
        {
            m_Selected = m_Selected->Parent;
        }
    }

    void BrowserModel::ExpandSelected()
    {
        if (!m_Selected || m_Selected->IsExpanded())
        {
            return;
        }

        m_Selected->Expand();

        m_Tree.InvalidateVisibility();
    }

    void BrowserModel::CollapseSelected()
    {
        if (!m_Selected || !m_Selected->IsExpanded())
        {
            return;
        }

        m_Selected->Collapse();

        m_Tree.InvalidateVisibility();
    }

    void BrowserModel::ToggleExpanded()
    {
        if (!m_Selected)
            return;

        m_Selected->Toggle();

        m_Tree.InvalidateVisibility();
    }
}