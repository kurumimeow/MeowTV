#pragma once
#include "../media/LibraryItem.hpp"
#include <memory>
#include <utility>
#include <vector>

namespace MeowTV
{
    struct ProviderResult
    {
        std::vector<std::shared_ptr<LibraryItem>> Items;

        template<typename T>
        std::shared_ptr<T> Add()
        {
            auto item = std::make_shared<T>();

            Items.emplace_back(item);

            return item;
        }

        void Append(ProviderResult&& other)
        {
            Items.reserve(Items.size() + other.Items.size());

            for (auto& item : other.Items)
                Items.emplace_back(std::move(item));

            other.Items.clear();
        }

        void Clear()
        {
            Items.clear();
        }

        bool Empty() const
        {
            return Items.empty();
        }
    };
}