#pragma once
#include "../browser/BrowserModel.hpp"
#include "../browser/BrowserTree.hpp"
#include <string_view>

namespace MeowTV
{
    class SearchModel
    {
    public:
        explicit SearchModel(const BrowserTree& source);

        BrowserTree& Tree();
        const BrowserTree& Tree() const;

        BrowserModel& Browser();
        const BrowserModel& Browser() const;

        void Search(std::string_view query);
        void SyncChildren(ObjectId folderId);

    private:
        const BrowserTree& m_Source;

        static bool Matches(std::string_view text, std::string_view query);
        static bool IsSearchableNode(const BrowserNode* node);

    private:
        BrowserTree m_Tree;
        BrowserModel m_Browser;
    };
}
