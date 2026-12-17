#pragma once
#include <string>
#include <string_view>
#include <vector>
#include <utility>
#include <cstddef>

namespace MeowTV
{
    class HttpCollection
    {
    public:
        using Item = std::pair<std::string, std::string>;

        void Add(std::string name, std::string value);
        void Set(std::string name, std::string value);
        bool Remove(std::string_view name);
        bool Contains(std::string_view name) const;
        std::string_view Get(std::string_view name) const;

        void Clear();
        bool Empty() const;
        std::size_t Size() const;

        auto begin()
        {
            return m_Items.begin();
        }

        auto end()
        {
            return m_Items.end();
        }

        auto begin() const
        {
            return m_Items.begin();
        }

        auto end() const
        {
            return m_Items.end();
        }

    protected:
        std::vector<Item> m_Items;
    };
}