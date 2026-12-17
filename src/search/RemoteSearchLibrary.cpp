#include "RemoteSearchLibrary.hpp"
#include "../media/LibraryItem.hpp"
#include <utility>

namespace MeowTV
{
    RemoteSearchLibrary::RemoteSearchLibrary(MediaLibrary& library) :
        m_Library(library)
    {
    }

    void RemoteSearchLibrary::Clear()
    {
        for (const auto id : m_Items)
            m_Library.Remove(id);

        m_Items.clear();
    }

    RemoteSearchLibrary::RetiredItems RemoteSearchLibrary::Detach()
    {
        RetiredItems previous;
        previous.reserve(m_Items.size());

        for (const auto id : m_Items)
        {
            std::shared_ptr<LibraryItem> item = m_Library.Get<Media>(id);

            if (!item)
                item = m_Library.Get<Folder>(id);

            if (item)
                previous.emplace_back(std::move(item));

            m_Library.Remove(id);
        }

        m_Items.clear();

        return previous;
    }

    void RemoteSearchLibrary::Add(const std::shared_ptr<LibraryItem>& item)
    {
        if (!item)
            return;

        m_Items.insert(item->Id);
    }

    void RemoteSearchLibrary::Add(const ProviderResult& result)
    {
        for (const auto& item : result.Items)
            Add(item);
    }
}
