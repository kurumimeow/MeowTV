#pragma once
#include "LibraryItem.hpp"

namespace MeowTV
{
    class Folder final : public LibraryItem
    {
    public:
        FolderType Type{};
        CategoryType Category{};
        bool ChildrenLoaded = true;
        bool ChildrenLoading = false;

        static constexpr LibraryItemType ClassType = LibraryItemType::Folder;

        LibraryItemType ItemType() const override
        {
            return LibraryItemType::Folder;
        }
    };
}