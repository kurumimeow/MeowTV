#include "MediaLibrary.hpp"

namespace MeowTV
{
    bool MediaLibrary::Contains(ObjectId id) const
    {
        return m_Items.contains(id);
    }

    void MediaLibrary::Remove(ObjectId id)
    {
        m_Items.erase(id);
    }

    void MediaLibrary::Clear()
    {
        m_Items.clear();
    }

    MediaLibrary::ItemMap MediaLibrary::Detach()
    {
        ItemMap previous = std::move(m_Items);

        return previous;
    }

    MediaContext MediaLibrary::BuildContext(const Media& media) const
    {
        MediaContext context;
        context.Media = media.Name;

        ObjectId parentId = media.ParentId;

        while (parentId != RootObjectId)
        {
            const auto it = m_Items.find(parentId);

            if (it == m_Items.end() || !it->second)
                break;

            const auto& item = it->second;

            if (item->ItemType() == LibraryItemType::Folder)
            {
                const auto folder =
                    std::static_pointer_cast<Folder>(item);

                switch (folder->Type)
                {
                case FolderType::Series:
                case FolderType::VodSeries:
                    if (context.Series.empty())
                        context.Series = folder->Name;
                    break;

                case FolderType::Season:
                case FolderType::VodSeason:
                    if (context.Season.empty())
                        context.Season = folder->Name;
                    break;

                default:
                    break;
                }
            }

            parentId = item->ParentId;
        }

        return context;
    }

    void MediaLibrary::Add(std::shared_ptr<LibraryItem> item)
    {
        if (!item)
            return;

        m_Items[item->Id] = std::move(item);
    }
}