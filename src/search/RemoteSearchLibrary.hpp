#pragma once
#include "../core/Types.hpp"
#include "../media/MediaLibrary.hpp"
#include "../result/ProviderResult.hpp"
#include <memory>
#include <unordered_set>
#include <vector>

namespace MeowTV
{
    class LibraryItem;

    class RemoteSearchLibrary
    {
    public:
        using ItemSet = std::unordered_set<ObjectId>;
        using RetiredItems = std::vector<std::shared_ptr<LibraryItem>>;

        explicit RemoteSearchLibrary(MediaLibrary& library);

        void Clear();
        RetiredItems Detach();
        void Add(const std::shared_ptr<LibraryItem>& item);
        void Add(const ProviderResult& result);

    private:
        MediaLibrary& m_Library;
        ItemSet m_Items;
    };
}
