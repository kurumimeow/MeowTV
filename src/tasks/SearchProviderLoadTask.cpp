#include "SearchProviderLoadTask.hpp"
#include "../app/Application.hpp"
#include "../browser/BrowserNode.hpp"
#include "../browser/BrowserTree.hpp"
#include "../library/ContentBuilder.hpp"
#include "../media/Folder.hpp"
#include "../media/MediaLibrary.hpp"
#include "../providers/base/IProvider.hpp"
#include "../providers/data/ProviderData.hpp"
#include "../search/SearchModel.hpp"
#include "../workspace/Workspace.hpp"

#include <utility>

namespace MeowTV
{
    SearchProviderLoadTask::SearchProviderLoadTask(
        Application& app,
        IProvider& provider,
        std::vector<ObjectId> folderIds,
        std::string query)
        :
        m_App(app),
        m_Provider(provider),
        m_FolderIds(std::move(folderIds)),
        m_Query(std::move(query))
    {
    }

    std::unique_ptr<Folder> SearchProviderLoadTask::SnapshotFolder(const Folder& folder)
    {
        auto snapshot = std::make_unique<Folder>();

        snapshot->Id = folder.Id;
        snapshot->ParentId = folder.ParentId;
        snapshot->Name = folder.Name;
        snapshot->Logo = folder.Logo;
        snapshot->Type = folder.Type;
        snapshot->Category = folder.Category;
        snapshot->ChildrenLoaded = folder.ChildrenLoaded;
        snapshot->ChildrenLoading = folder.ChildrenLoading;

        if (folder.ProviderData)
        {
            auto data = std::make_unique<ProviderData>();
            data->Json() = folder.ProviderData->Json();
            snapshot->ProviderData = std::move(data);
        }

        return snapshot;
    }

    void SearchProviderLoadTask::Execute()
    {
        m_Results.clear();
        m_Results.reserve(m_FolderIds.size());

        auto& workspace = m_App.GetWorkspace();
        auto& tree = workspace.Tree();
        auto& library = workspace.Library();

        for (const auto folderId : m_FolderIds)
        {
            if (IsCancellationRequested())
                return;

            const auto folder = library.Get<Folder>(folderId);

            if (!folder || folder->ChildrenLoaded)
            {
                continue;
            }

            auto* node = tree.FindNode(folderId);
            if (!node || !node->Item)
                continue;

            auto snapshot = SnapshotFolder(*folder);

            LoadResult loaded;
            loaded.FolderId = folderId;
            loaded.Success = m_Provider.LoadChildren(*snapshot, loaded.Result);

            m_Results.emplace_back(std::move(loaded));
        }
    }

    void SearchProviderLoadTask::Complete()
    {
        m_App.EndLoading(*this);

        auto& workspace = m_App.GetWorkspace();
        auto& tree = workspace.Tree();
        auto& library = workspace.Library();
        auto& builder = workspace.Builder();

        // Always release the loading flag, including when the user cancelled
        // the search while the provider was loading.
        for (const auto folderId : m_FolderIds)
        {
            auto folder = library.Get<Folder>(folderId);

            if (folder)
                folder->ChildrenLoading = false;
        }

        if (IsCancellationRequested())
            return;

        for (auto& loaded : m_Results)
        {
            auto folder = library.Get<Folder>(loaded.FolderId);

            if (!folder || !loaded.Success)
                continue;

            if (!builder.Append(loaded.FolderId, loaded.Result))
            {
                continue;
            }

            folder->ChildrenLoaded = true;
        }

        workspace.Search().Search(std::string_view(m_Query));
    }
}
