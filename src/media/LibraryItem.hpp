#pragma once
#include "../core/Types.hpp"
#include "../providers/data/ProviderData.hpp"
#include <string>

namespace MeowTV
{
    class LibraryItem
    {
    public:
        virtual ~LibraryItem() = default;
        virtual LibraryItemType ItemType() const = 0;

        ObjectId Id{};
        ObjectId ParentId{};
        std::string Name;
        std::string Logo;
        std::string Description;
        std::unique_ptr<ProviderData> ProviderData;
    };
}