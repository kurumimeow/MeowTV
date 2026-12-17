#include "ProviderLoadChildrenTask.hpp"
#include "../app/Application.hpp"
#include "../library/ContentBuilder.hpp"
#include "../media/MediaLibrary.hpp"
#include "../providers/base/IProvider.hpp"
#include "../providers/data/ProviderData.hpp"

namespace MeowTV
{
    ProviderLoadChildrenTask::ProviderLoadChildrenTask(
        Application& app,
        IProvider& provider,
        const Folder& folder,
        BrowserTree& targetTree)
        :
        m_App(app),
        m_Provider(provider),
        m_TargetTree(targetTree)
    {
        /*
         * Create a snapshot for the background task.
         *
         * We cannot copy Folder directly because it
         * owns ProviderData through unique_ptr.
         */
        m_Folder.Id = folder.Id;
        m_Folder.ParentId = folder.ParentId;
        m_Folder.Name = folder.Name;
        m_Folder.Logo = folder.Logo;
        m_Folder.Type = folder.Type;
        m_Folder.Category = folder.Category;
        m_Folder.ChildrenLoaded = folder.ChildrenLoaded;
        m_Folder.ChildrenLoading = folder.ChildrenLoading;

        if (folder.ProviderData)
        {
            auto data = std::make_unique<ProviderData>();

            data->Json() = folder.ProviderData->Json();

            m_Folder.ProviderData = std::move(data);
        }
    }

    void ProviderLoadChildrenTask::Execute()
    {
        if (IsCancellationRequested())
            return;

        m_Success = m_Provider.LoadChildren(m_Folder, m_Result);
    }

    void ProviderLoadChildrenTask::Complete()
    {
        m_App.EndLoading(*this);

        auto& workspace = m_App.GetWorkspace();

        auto folder = workspace.Library().Get<Folder>(m_Folder.Id);

        if (!folder)
            return;

        folder->ChildrenLoading = false;

        if (IsCancellationRequested() || !m_Success)
            return;

        ContentBuilder builder(m_TargetTree, workspace.Library());

        if (!builder.Append(m_Folder.Id, m_Result))
        {
            return;
        }

        folder->ChildrenLoaded = true;

        if (&m_TargetTree == &workspace.Search().Tree())
        {
            workspace.RemoteSearch().Add(m_Result);
        }

        if (&m_TargetTree == &workspace.Tree())
        {
            // Search reuses the same LibraryItem objects as Browser. Mirror the
            // children that the normal Browser load just appended.
            workspace.Search().SyncChildren(m_Folder.Id);
        }
    }
}