#include "SearchModel.hpp"
#include "../browser/BrowserNode.hpp"
#include "../media/Folder.hpp"
#include <algorithm>
#include <cctype>

namespace MeowTV
{
    SearchModel::SearchModel(const BrowserTree& source) :
        m_Source(source),
        m_Browser(m_Tree)
    {
    }

    BrowserTree& SearchModel::Tree()
    {
        return m_Tree;
    }

    const BrowserTree& SearchModel::Tree() const
    {
        return m_Tree;
    }

    BrowserModel& SearchModel::Browser()
    {
        return m_Browser;
    }

    const BrowserModel& SearchModel::Browser() const
    {
        return m_Browser;
    }

    void SearchModel::Search(std::string_view query)
    {
        if (query.empty())
            return;

        for (const auto& node : m_Source.Nodes())
        {
            auto* sourceNode = node.get();

            if (!IsSearchableNode(sourceNode) || !sourceNode->Item)
            {
                continue;
            }

            if (!Matches(sourceNode->Item->Name, query))
                continue;

            auto* resultNode = m_Tree.CreateNode(m_Tree.Root(), sourceNode->Item);

            if (sourceNode->Item->ItemType() == LibraryItemType::Folder)
            {
                for (auto* child : sourceNode->Children)
                {
                    if (!child || !child->Item)
                        continue;

                    m_Tree.CreateNode(resultNode, child->Item);
                }
            }
        }

        m_Tree.InvalidateVisibility();
        m_Browser.Select(m_Tree.Root());
    }

    void SearchModel::SyncChildren(ObjectId folderId)
    {
        auto* sourceNode = m_Source.FindNode(folderId);
        auto* searchNode = m_Tree.FindNode(folderId);

        if (!sourceNode || !searchNode)
            return;

        for (auto* child : sourceNode->Children)
        {
            if (!child || !child->Item)
                continue;

            const bool alreadyPresent =
                std::any_of(
                    searchNode->Children.begin(),
                    searchNode->Children.end(),
                    [child](const BrowserNode* existing)
                    {
                        return existing &&
                            existing->Item &&
                            existing->Item->Id == child->Item->Id;
                    });

            if (alreadyPresent)
                continue;

            m_Tree.CreateNode(searchNode, child->Item);
        }

        m_Tree.InvalidateVisibility();
    }

    bool SearchModel::Matches(std::string_view text, std::string_view query)
    {
        if (query.empty() || query.size() > text.size())
        {
            return false;
        }

        for (std::size_t start = 0; start + query.size() <= text.size(); ++start)
        {
            bool matches = true;

            for (std::size_t offset = 0; offset < query.size(); ++offset)
            {
                const auto left = static_cast<unsigned char>(text[start + offset]);

                const auto right = static_cast<unsigned char>(query[offset]);

                if (std::tolower(left) != std::tolower(right))
                {
                    matches = false;
                    break;
                }
            }

            if (matches)
                return true;
        }

        return false;
    }

    bool SearchModel::IsSearchableNode(const BrowserNode* node)
    {
        if (!node ||
            !node->Parent ||
            node->IsRoot() ||
            !node->Item)
        {
            return false;
        }

        if (node->Parent->IsRoot())
            return true;

        if (node->Parent->Item && node->Parent->Item->ItemType() == LibraryItemType::Folder)
        {
            const auto* folder = static_cast<const Folder*>(node->Parent->Item.get());

            return folder->Type == FolderType::Category;
        }

        return false;
    }
}
