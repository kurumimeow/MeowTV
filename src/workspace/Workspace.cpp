#include "Workspace.hpp"
#include "../browser/BrowserNode.hpp"
#include "../media/LibraryItem.hpp"
#include "../media/Folder.hpp"
#include "../media/Media.hpp"
#include "../player/mpv/MPVPlayer.hpp"
#include <utility>

namespace MeowTV
{
    Workspace::Workspace() :
        m_Player(std::make_unique<MPVPlayer>()),
        m_Browser(m_Tree),
        m_Search(m_Tree),
        m_Guide(m_Tree),
        m_RemoteSearch(m_Library),
        m_Builder(m_Tree, m_Library)
    {
    }

    BrowserTree& Workspace::Tree()
    {
        return m_Tree;
    }

    BrowserModel& Workspace::Browser()
    {
        return m_Browser;
    }

    SearchModel& Workspace::Search()
    {
        return m_Search;
    }

    const SearchModel& Workspace::Search() const
    {
        return m_Search;
    }

    GuideModel& Workspace::Guide()
    {
        return m_Guide;
    }

    const GuideModel& Workspace::Guide() const
    {
        return m_Guide;
    }

    RemoteSearchLibrary& Workspace::RemoteSearch()
    {
        return m_RemoteSearch;
    }

    const RemoteSearchLibrary& Workspace::RemoteSearch() const
    {
        return m_RemoteSearch;
    }

    MediaLibrary& Workspace::Library()
    {
        return m_Library;
    }

    ContentBuilder& Workspace::Builder()
    {
        return m_Builder;
    }

    PlaybackModel& Workspace::Playback()
    {
        return m_Playback;
    }

    const PlaybackModel& Workspace::Playback() const
    {
        return m_Playback;
    }

    IPlayer& Workspace::Player()
    {
        return *m_Player;
    }

    const IPlayer& Workspace::Player() const
    {
        return *m_Player;
    }

    void Workspace::SetActiveContentView(
        ActiveContentView view)
    {
        m_ActiveContentView = view;
    }

    ActiveContentView Workspace::GetActiveContentView() const
    {
        return m_ActiveContentView;
    }

    std::shared_ptr<LibraryItem> Workspace::SelectedItem() const
    {
        const BrowserNode* node = nullptr;

        switch (m_ActiveContentView)
        {
        case ActiveContentView::Browser:
            node = m_Browser.Selected();
            break;
        case ActiveContentView::Search:
            node = m_Search.Browser().Selected();
            break;
        case ActiveContentView::Guide:
            node = m_Guide.Browser().Selected();
            break;
        case ActiveContentView::None:
        default:
            break;
        }

        return node ? node->Item : std::shared_ptr<LibraryItem>{};
    }

    std::shared_ptr<Folder> Workspace::SelectedFolder() const
    {
        auto item = SelectedItem();
        if (!item || item->ItemType() != LibraryItemType::Folder)
            return {};

        return std::static_pointer_cast<Folder>(std::move(item));
    }

    std::shared_ptr<Media> Workspace::SelectedMedia() const
    {
        auto item = SelectedItem();
        if (!item || item->ItemType() != LibraryItemType::Media)
            return {};

        return std::static_pointer_cast<Media>(std::move(item));
    }

    Workspace::RetiredData Workspace::Clear()
    {
        // Stop playback from the previous profile before detaching its data.
        m_Player->Stop();
        m_Playback.Stop();
        
        RetiredData previous;

        // Detach the old data from the live models. The returned containers
        // can be destroyed on a worker without the frontend reading them.
        m_RemoteSearch.Clear();
        previous.Tree = m_Tree.Detach();
        previous.SearchTree = m_Search.Tree().Detach();
        previous.Guide = m_Guide.Detach();
        previous.Library = m_Library.Detach();
        previous.BuilderItems = m_Builder.Detach();

        // BrowserModel keeps raw BrowserNode pointers, so move every selection
        // to the newly-created roots before the detached nodes are released.
        m_Browser.Select(m_Tree.Root());
        m_Search.Browser().Select(m_Search.Tree().Root());

        return previous;
    }
}
