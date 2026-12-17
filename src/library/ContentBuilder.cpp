#include "ContentBuilder.hpp"
#include <utility>

namespace MeowTV
{
    ContentBuilder::ContentBuilder(BrowserTree& tree, MediaLibrary& library) :
        m_Tree(tree),
        m_Library(library)
    {
    }

    void ContentBuilder::Build(const ProviderResult& result)
    {
        m_Tree.Clear();
        m_Library.Clear();

        BuildMap(result);

        AddItems(m_Tree.Root(), RootObjectId);
    }

    ContentBuilder::ItemMap ContentBuilder::Detach()
    {
        ItemMap previous = std::move(m_Items);

        return previous;
    }

    bool ContentBuilder::Append(ObjectId parentId, const ProviderResult& result)
    {
        BrowserNode* parent = parentId == RootObjectId ? m_Tree.Root() : m_Tree.FindNode(parentId);

        if (!parent)
            return false;

        BuildMap(result);

        AddItems(parent, parentId);

        return true;
    }

    void ContentBuilder::BuildMap(const ProviderResult& result)
    {
        m_Items.clear();

        for (const auto& item : result.Items)
        {
            m_Items[item->ParentId].push_back(item);
        }
    }

    void ContentBuilder::AddItems(BrowserNode* parent, ObjectId parentId)
    {
        auto it = m_Items.find(parentId);

        if (it == m_Items.end())
            return;

        for (const auto& item : it->second)
        {
            m_Library.Add(item);

            auto* node = m_Tree.CreateNode(parent, item);

            AddItems(node, item->Id);
        }
    }
}
