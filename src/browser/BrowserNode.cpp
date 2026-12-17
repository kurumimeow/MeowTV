#include "BrowserNode.hpp"

namespace MeowTV
{
    bool BrowserNode::IsExpanded() const
    {
        return m_Expanded;
    }

    void BrowserNode::Expand()
    {
        m_Expanded = true;
    }

    void BrowserNode::Collapse()
    {
        m_Expanded = false;
    }

    void BrowserNode::Toggle()
    {
        m_Expanded = !m_Expanded;
    }

    bool BrowserNode::IsFiltered() const
    {
        return m_Filtered;
    }

    void BrowserNode::SetFiltered(bool filtered)
    {
        m_Filtered = filtered;
    }

    bool BrowserNode::HasChildren() const
    {
        return !Children.empty();
    }

    bool BrowserNode::IsRoot() const
    {
        return Parent == nullptr;
    }
}