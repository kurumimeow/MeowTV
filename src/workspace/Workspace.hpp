#pragma once
#include "../browser/BrowserModel.hpp"
#include "../browser/BrowserTree.hpp"
#include "../guide/GuideModel.hpp"
#include "../library/ContentBuilder.hpp"
#include "../media/MediaLibrary.hpp"
#include "../player/IPlayer.hpp"
#include "../player/PlaybackModel.hpp"
#include "../search/RemoteSearchLibrary.hpp"
#include "../search/SearchModel.hpp"
#include <memory>

namespace MeowTV
{
    class LibraryItem;
    class Folder;    
    class Media;

    enum class ActiveContentView
    {
        None,
        Browser,
        Search,
        Guide
    };

    class Workspace
    {
    public:
        struct RetiredData
        {
            BrowserTree::RetiredData Tree;
            BrowserTree::RetiredData SearchTree;
            GuideModel::RetiredData Guide;
            MediaLibrary::ItemMap Library;
            ContentBuilder::ItemMap BuilderItems;
        };

        Workspace();

        BrowserTree& Tree();
        BrowserModel& Browser();

        SearchModel& Search();
        const SearchModel& Search() const;

        GuideModel& Guide();
        const GuideModel& Guide() const;

        RemoteSearchLibrary& RemoteSearch();
        const RemoteSearchLibrary& RemoteSearch() const;

        MediaLibrary& Library();
        ContentBuilder& Builder();

        PlaybackModel& Playback();
        const PlaybackModel& Playback() const;

        IPlayer& Player();
        const IPlayer& Player() const;

        RetiredData Clear();

        void SetActiveContentView(ActiveContentView view);        

        std::shared_ptr<LibraryItem> SelectedItem() const;
        std::shared_ptr<Folder> SelectedFolder() const;
        std::shared_ptr<Media> SelectedMedia() const;

    private:
        ActiveContentView GetActiveContentView() const;

    private:
        BrowserTree m_Tree;
        BrowserModel m_Browser;
        SearchModel m_Search;
        GuideModel m_Guide;

        MediaLibrary m_Library;
        RemoteSearchLibrary m_RemoteSearch;
        ContentBuilder m_Builder;

        PlaybackModel m_Playback;
        std::unique_ptr<IPlayer> m_Player;

        ActiveContentView m_ActiveContentView = ActiveContentView::None;
    };
}
