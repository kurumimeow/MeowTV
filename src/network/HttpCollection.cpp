#include "HttpCollection.hpp"
#include <algorithm>

namespace MeowTV
{
    void HttpCollection::Add(std::string name, std::string value)
    {
        m_Items.emplace_back(std::move(name), std::move(value));
    }

    void HttpCollection::Set(std::string name, std::string value)
    {
        for (auto& [n, v] : m_Items)
        {
            if (n == name)
            {
                v = std::move(value);
                return;
            }
        }

        Add(std::move(name), std::move(value));
    }

    bool HttpCollection::Remove(std::string_view name)
    {
        auto oldSize = m_Items.size();

        std::erase_if(m_Items,
            [&](const Item& item)
            {
                return item.first == name;
            });

        return oldSize != m_Items.size();
    }

    bool HttpCollection::Contains(std::string_view name) const
    {
        return std::ranges::any_of(m_Items,
            [&](const Item& item)
            {
                return item.first == name;
            });
    }

    std::string_view HttpCollection::Get(std::string_view name) const
    {
        for (const auto& [n, v] : m_Items)
        {
            if (n == name)
                return v;
        }

        return {};
    }

    void HttpCollection::Clear()
    {
        m_Items.clear();
    }

    bool HttpCollection::Empty() const
    {
        return m_Items.empty();
    }

    std::size_t HttpCollection::Size() const
    {
        return m_Items.size();
    }
}