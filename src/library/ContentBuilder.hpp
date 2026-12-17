#pragma once
#include "../browser/BrowserTree.hpp"
#include "../core/Types.hpp"
#include "../media/LibraryItem.hpp"
#include "../media/MediaLibrary.hpp"
#include "../result/ProviderResult.hpp"
#include <memory>
#include <unordered_map>
#include <vector>

namespace MeowTV
{
    class ContentBuilder
    {
    public:
        using ItemList = std::vector<std::shared_ptr<LibraryItem>>;
        using ItemMap = std::unordered_map<ObjectId, ItemList>;

        ContentBuilder(BrowserTree& tree, MediaLibrary& library);

        void Build(const ProviderResult& result);
        bool Append(ObjectId parentId, const ProviderResult& result);
        ItemMap Detach();

    private:

        void BuildMap(const ProviderResult& result);
        void AddItems(BrowserNode* parent, ObjectId parentId);

    private:
        BrowserTree& m_Tree;
        MediaLibrary& m_Library;
        ItemMap m_Items;
    };
}