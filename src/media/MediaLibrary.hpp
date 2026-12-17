#pragma once
#include "Folder.hpp"
#include "LibraryItem.hpp"
#include "Media.hpp"
#include "MediaContext.hpp"
#include <memory>
#include <unordered_map>

namespace MeowTV
{
    template<typename T>
    concept LibraryObject = std::is_same_v<T, Folder> || std::is_same_v<T, Media>;

    class MediaLibrary
    {
    public:
        using ItemMap = std::unordered_map<ObjectId, std::shared_ptr<LibraryItem>>;

        bool Contains(ObjectId id) const;
        void Remove(ObjectId id);
        void Clear();
        ItemMap Detach();
        void Add(std::shared_ptr<LibraryItem> item);
        MediaContext BuildContext(const Media& media) const;

        template<LibraryObject T>
        std::shared_ptr<T> Create()
        {
            auto ptr = std::make_shared<T>();

            ptr->Id = m_NextId++;

            m_Items.insert_or_assign(ptr->Id, ptr);

            return ptr;
        }

        template<LibraryObject T>
        std::shared_ptr<T> Get(ObjectId id) const
        {
            auto it = m_Items.find(id);

            if (it == m_Items.end() || it->second->ItemType() != T::ClassType)
                return nullptr;

            return std::static_pointer_cast<T>(it->second);
        }

    private:
        ItemMap m_Items;
        ObjectId m_NextId = 1;
    };
}