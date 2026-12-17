#include "Application.hpp"
#include "../network/Curl.hpp"
#include "../tasks/ProviderLoadChildrenTask.hpp"
#include "../tasks/LocalSearchTask.hpp"
#include "../tasks/ProviderLoadDetailsTask.hpp"
#include "../tasks/ProviderLoadEPGTask.hpp"
#include "../tasks/ProviderLoadExtendedEPGTask.hpp"
#include "../tasks/ProviderPlaybackTask.hpp"
#include "../tasks/ProviderRefreshTask.hpp"
#include "../tasks/WorkspaceClearTask.hpp"
#include <algorithm>
#include <atomic>
#include <future>
#include <functional>
#include <thread>
#include <utility>

namespace MeowTV
{
    Application::Application() :
        m_Frontend(*this),
        m_Command(*this)
    {
    }

    bool Application::Initialize()
    {
        Curl::Initialize();

        if (!m_Renderer.Initialize("MeowTV", 1600, 900))
        {
            Curl::Shutdown();
            return false;
        }

        // libmpv's OpenGL render context must be created after MeowTV's WGL
        // context exists and is current.
        if (!m_Workspace.Player().Initialize())
        {
            m_Renderer.Shutdown();
            Curl::Shutdown();
            return false;
        }

        m_ProfileManager.Load();

        return true;
    }

    struct Application::RunState
    {
        std::atomic_bool Running{ true };
        std::promise<bool> ReadyPromise;
    };

    void Application::Run()
    {
        // Initialize() creates the WGL context on the HWND thread. Release it
        // before starting the render thread so only one thread owns it at a
        // time. This explicit hand-off is what lets rendering continue while
        // Windows blocks the HWND thread in its native move/resize loop.
        if (!m_Renderer.ReleaseCurrent())
            return;

        RunState state;
        auto renderReady = state.ReadyPromise.get_future();

        std::thread renderThread(&Application::RenderLoop, this, std::ref(state));

        if (!renderReady.get())
        {
            state.Running.store(false, std::memory_order_release);
            renderThread.join();
            return;
        }

        // The HWND stays on this thread. DefWindowProc may enter Windows'
        // modal move/resize loop here, but RenderLoop() is independent and
        // continues updating MPV, ImGui and OpenGL on the render thread.
        while (m_Renderer.ProcessEvents())
        {
        }

        state.Running.store(false, std::memory_order_release);
        renderThread.join();
    }

    void Application::RenderLoop(RunState& state)
    {
        if (!m_Renderer.MakeCurrent())
        {
            state.ReadyPromise.set_value(false);
            return;
        }

        state.ReadyPromise.set_value(true);

        while (state.Running.load(std::memory_order_acquire))
            RunFrame();

        // Shutdown() runs back on the HWND thread and re-acquires the context
        // before destroying MPV/ImGui/OpenGL resources.
        m_Renderer.ReleaseCurrent();
    }

    void Application::RunFrame()
    {
        // Application/UI/player state has one owner: the render thread. The
        // HWND thread only produces window/input events for this thread.
        m_Tasks.Update();
        UpdatePlayback();

        m_Renderer.BeginFrame();
        m_Frontend.Draw();
        m_Renderer.EndFrame();
    }

    void Application::UpdatePlayback()
    {
        auto& player = m_Workspace.Player();
        auto& playback = m_Workspace.Playback();

        player.Update();

        if (playback.Current())
            playback.SetState(player.State());
    }

    void Application::Shutdown()
    {
        m_ProfileManager.Save();
        m_Tasks.Shutdown();

        // Run() releases the WGL context from its render thread before joining.
        // Re-acquire it here because MPVPlayer::Shutdown() destroys OpenGL
        // textures/framebuffers owned by that context.
        m_Renderer.MakeCurrent();
        m_Workspace.Player().Shutdown();
        m_Renderer.Shutdown();
        Curl::Shutdown();
    }

    void Application::ClearWorkspaceAsync()
    {
        auto retiredWorkspace = m_Workspace.Clear();
        m_Tasks.Submit(std::make_unique<WorkspaceClearTask>(std::move(retiredWorkspace)));
    }

    void Application::RefreshAsync()
    {
        if (m_Refreshing || IsLoading())
            return;

        auto* profile = m_ProfileModel.Selected();

        if (!profile)
            return;

        // Detach the previous profile immediately, then release its data on a
        // worker while the new provider loads.
        ClearWorkspaceAsync();
        m_ProfileModel.Activate(nullptr);

        auto* provider = m_ProviderManager.Get(*profile);

        if (!provider)
            return;

        // Activation is independent from selection. Single-clicking another
        // profile later must not change which provider owns this workspace.
        m_ProfileModel.Activate(profile);

        m_Refreshing = true;

        auto task = m_Tasks.Submit(std::make_unique<ProviderRefreshTask>(*this, *provider));

        if (!task)
        {
            m_Refreshing = false;
            m_ProfileModel.Activate(nullptr);
            return;
        }

        BeginLoading(std::move(task), "Loading " + profile->Name);
    }

    void Application::PlayAsync()
    {
        auto selectedMedia = m_Workspace.SelectedMedia();

        if (!selectedMedia)
            return;

        auto media = m_Workspace.Library().Get<Media>(selectedMedia->Id);

        if (!media)
            return;

        PlayAsync(media);
    }

    void Application::PlayAsync(const std::shared_ptr<Media>& media)
    {
        if (!media || !media->IsPlayable())
            return;

        // Playback belongs to the profile that populated the current
        // workspace, not whichever profile row is merely selected.
        auto* profile = m_ProfileModel.Activated();

        if (!profile)
            return;

        auto* provider = m_ProviderManager.Get(*profile);

        if (!provider)
            return;

        // Mark this media as the current playback request immediately. This
        // also lets ProviderPlaybackTask::Complete() ignore an older request
        // if the user selects another channel before its URL finishes resolving.
        m_Workspace.Playback().SetCurrent(media);
        m_Workspace.Playback().SetState(PlaybackState::Opening);

        auto task = m_Tasks.Submit(
            std::make_unique<ProviderPlaybackTask>(
                *this,
                *provider,
                std::shared_ptr<Media>(media),
                profile->Id,
                PlaybackTaskMode::Play));

        if (!task)
            m_Workspace.Playback().Stop();
    }

    bool Application::ReplayAsync()
    {
        // Copy the retained shared_ptr so a temporary Search result remains
        // alive for the duration of the replay request.
        auto media = m_Workspace.Playback().Current();

        if (!media || !media->IsPlayable())
            return false;

        auto* profile = m_ProfileModel.Activated();

        if (!profile)
            return false;

        auto* provider = m_ProviderManager.Get(*profile);

        if (!provider)
            return false;

        auto task = m_Tasks.Submit(
            std::make_unique<ProviderPlaybackTask>(
                *this,
                *provider,
                std::move(media),
                profile->Id,
                PlaybackTaskMode::Replay));

        if (!task)
            return false;

        m_Workspace.Playback().SetState(PlaybackState::Opening);

        return true;
    }

    void Application::SearchAsync(std::string_view query)
    {
        auto retiredRemoteItems = m_Workspace.RemoteSearch().Detach();
        auto retiredTree = m_Workspace.Search().Tree().Detach();

        m_Workspace.Search().Browser().Select(m_Workspace.Search().Tree().Root());

        std::string searchQuery;

        if (!query.empty() && !IsLoading())
        {
            auto* profile = m_ProfileModel.Activated();

            if (profile && m_ProviderManager.Get(*profile))
                searchQuery = query;
        }

        const bool searching = !searchQuery.empty();

        auto task = m_Tasks.Submit(
            std::make_unique<LocalSearchTask>(
                *this,
                std::move(searchQuery),
                std::move(retiredTree),
                std::move(retiredRemoteItems)));

        if (!task || !searching)
            return;

        BeginLoading(std::move(task), "Searching");
    }

    void Application::LoadSearchChildrenAsync()
    {
        if (IsLoading())
            return;

        auto* searchNode = m_Workspace.Search().Browser().Selected();

        if (!searchNode || !searchNode->Item || searchNode->Item->ItemType() != LibraryItemType::Folder)
        {
            return;
        }

        auto* folder = static_cast<Folder*>(searchNode->Item.get());

        // Search references the same Folder objects as Browser. If the
        // Browser has already loaded this folder, do not issue another
        // provider request; just mirror the Browser children into the
        // currently selected Search node.
        if (folder->ChildrenLoaded)
        {
            m_Workspace.Search().SyncChildren(folder->Id);
            return;
        }

        if (folder->ChildrenLoading)
            return;

        // Search-only remote folders do not have a BrowserNode. Use the same
        // provider child-loading task, but build its result directly into the
        // Search tree. Browser-backed folders continue through the normal
        // Browser loading pipeline below.
        auto* browserNode = m_Workspace.Tree().FindNode(folder->Id);

        if (!browserNode || !browserNode->Item)
        {
            auto* profile = m_ProfileModel.Activated();

            if (!profile)
                return;

            auto* provider = m_ProviderManager.Get(*profile);

            if (!provider)
                return;

            folder->ChildrenLoading = true;

            auto task = m_Tasks.Submit(
                std::make_unique<ProviderLoadChildrenTask>(
                    *this,
                    *provider,
                    *folder,
                    m_Workspace.Search().Tree()));

            if (!task)
            {
                folder->ChildrenLoading = false;
                return;
            }

            BeginLoading(std::move(task), "Loading " + folder->Name);

            return;
        }
        // LoadChildrenAsync() intentionally reads the selected Browser node.
        // Temporarily select the corresponding Browser node so the existing
        // task, snapshotting and provider logic are reused. Restore the
        // previous Browser selection immediately after the task is queued;
        // the task already owns its Folder snapshot at that point.
        auto* previousBrowserNode = m_Workspace.Browser().Selected();

        m_Workspace.Browser().Select(browserNode);
        LoadChildrenAsync();
        m_Workspace.Browser().Select(previousBrowserNode);
    }

    void Application::LoadChildrenAsync()
    {
        if (IsLoading())
            return;

        auto* node = m_Workspace.Browser().Selected();

        if (!node)
            return;

        auto* item = node->Item.get();

        if (!item || item->ItemType() != LibraryItemType::Folder)
            return;

        auto* folder = static_cast<Folder*>(item);

        if (folder->ChildrenLoaded || folder->ChildrenLoading)
            return;

        auto* profile = m_ProfileModel.Activated();

        if (!profile)
            return;

        auto* provider = m_ProviderManager.Get(*profile);

        if (!provider)
            return;

        folder->ChildrenLoading = true;

        auto task = m_Tasks.Submit(
            std::make_unique<ProviderLoadChildrenTask>(
                *this,
                *provider,
                *folder,
                m_Workspace.Tree()));

        if (!task)
        {
            folder->ChildrenLoading = false;
            return;
        }

        BeginLoading(std::move(task), "Loading " + folder->Name);
    }

    void Application::LoadGuideEPGAsync()
    {
        if (IsLoading())
            return;

        auto* profile = m_ProfileModel.Activated();

        if (!profile)
            return;

        auto* provider = m_ProviderManager.Get(*profile);

        if (!provider)
            return;

        // Detach the current EPG immediately and snapshot the current live
        // channels. The old, potentially large model is released by the
        // worker task so refresh does not stall rendering/playback.
        auto previousEPG = m_Workspace.Guide().Reset();

        auto task = m_Tasks.Submit(
            std::make_unique<ProviderLoadEPGTask>(
                *this,
                *provider,
                profile->Id,
                std::move(previousEPG)));

        if (!task)
            return;

        BeginLoading(std::move(task), "Loading EPG");
    }

    void Application::LoadGuideChannelExtendedEPGAsync()
    {
		const auto media = m_Workspace.SelectedMedia();
        const auto* profile = m_ProfileModel.Activated();

        if (!media || !profile || profile->Type() == ProviderType::M3U || media->Type != MediaType::Live)
            return;

        auto* provider = m_ProviderManager.Get(*profile);
        if (!provider)
            return;

        // Workspace resolves the selected media from the active content view,
        // so this works the same way from Browser, Search, and Guide.
        // Deliberately submit a new request for every channel selection.
        m_Tasks.Submit(
            std::make_unique<ProviderLoadExtendedEPGTask>(
                *this,
                *provider,
                profile->Id,
                media));
    }

    void Application::LoadSelectedDetailsAsync()
    {
        auto selectedMedia = m_Workspace.SelectedMedia();

        if (!selectedMedia)
            return;

        auto* media = selectedMedia.get();

        if (media->Type != MediaType::Movie)
            return;

        if (media->DetailsLoaded || media->DetailsLoading)
        {
            return;
        }

        auto* profile = m_ProfileModel.Activated();

        if (!profile)
            return;

        auto* provider = m_ProviderManager.Get(*profile);

        if (!provider)
            return;

        media->DetailsLoading = true;

        m_Tasks.Submit(std::make_unique<ProviderLoadDetailsTask>(*this, *provider, *media));
    }

    void Application::DownloadImageAsync(std::string url)
    {
        if (url.empty() || m_ImageDownloadsInProgress.contains(url))
            return;

        const auto completed = std::find_if(
            m_CompletedImageDownloads.begin(),
            m_CompletedImageDownloads.end(),
            [&url](const DownloadedImage& image)
            {
                return image.Url == url;
            });

        if (completed != m_CompletedImageDownloads.end())
            return;

        m_ImageDownloadsInProgress.insert(url);

        auto task = m_Tasks.Submit(std::make_unique<ImageDownloadTask>(
            url,
            [this](DownloadedImage image)
            {
                OnImageDownloaded(std::move(image));
            }));

        if (!task)
            m_ImageDownloadsInProgress.erase(url);
    }

    void Application::OnImageDownloaded(DownloadedImage image)
    {
        m_ImageDownloadsInProgress.erase(image.Url);

        // Keep a small shared cache so multiple views can use the same completed
        // download without consuming it for one another.
        m_CompletedImageDownloads.push_back(std::move(image));

        while (m_CompletedImageDownloads.size() > 3)
        {
            m_CompletedImageDownloads.pop_front();
        }
    }

    bool Application::GetDownloadedImage(std::string_view url, DownloadedImage& image) const
    {
        const auto it = std::find_if(
            m_CompletedImageDownloads.begin(),
            m_CompletedImageDownloads.end(),
            [url](const DownloadedImage& result)
            {
                return result.Url == url;
            });

        if (it == m_CompletedImageDownloads.end())
            return false;

        image = *it;

        return true;
    }

    BrowserTree& Application::Tree()
    {
        return m_Workspace.Tree();
    }

    BrowserModel& Application::Browser()
    {
        return m_Workspace.Browser();
    }

    SearchModel& Application::Search()
    {
        return m_Workspace.Search();
    }

    const SearchModel& Application::Search() const
    {
        return m_Workspace.Search();
    }

    MediaLibrary& Application::Library()
    {
        return m_Workspace.Library();
    }

    ProfileManager& Application::Profiles()
    {
        return m_ProfileManager;
    }

    ProfileModel& Application::ProfileSelection()
    {
        return m_ProfileModel;
    }

    Renderer& Application::GetRenderer()
    {
        return m_Renderer;
    }

    Command& Application::Commands()
    {
        return m_Command;
    }

    const Command& Application::Commands() const
    {
        return m_Command;
    }

    PlaybackModel& Application::Playback()
    {
        return m_Workspace.Playback();
    }

    const PlaybackModel& Application::Playback() const
    {
        return m_Workspace.Playback();
    }

    IPlayer& Application::Player()
    {
        return m_Workspace.Player();
    }

    const IPlayer& Application::Player() const
    {
        return m_Workspace.Player();
    }

    TaskSystem& Application::Tasks()
    {
        return m_Tasks;
    }

    const TaskSystem& Application::Tasks() const
    {
        return m_Tasks;
    }

    bool Application::IsRefreshing() const
    {
        return m_Refreshing;
    }

    void Application::SetRefreshing(bool refreshing)
    {
        m_Refreshing = refreshing;
    }

    bool Application::IsLoading() const
    {
        return static_cast<bool>(m_LoadingTask);
    }

    bool Application::IsCancellingLoading() const
    {
        return m_LoadingTask && m_LoadingTask->IsCancellationRequested();
    }

    std::string_view Application::LoadingText() const
    {
        return m_LoadingText;
    }

    void Application::CancelLoading()
    {
        if (!m_LoadingTask)
            return;

        m_LoadingTask->Cancel();
    }

    void Application::BeginLoading(std::shared_ptr<IBackgroundTask> task, std::string text)
    {
        m_LoadingTask = std::move(task);
        m_LoadingText = std::move(text);
    }

    void Application::EndLoading(const IBackgroundTask& task)
    {
        // Ignore completion from an unrelated background task. Only the
        // task currently represented by the modal is allowed to close it.
        if (!m_LoadingTask || m_LoadingTask.get() != &task)
        {
            return;
        }

        m_LoadingTask.reset();
        m_LoadingText.clear();
    }

    Workspace& Application::GetWorkspace()
    {
        return m_Workspace;
    }

    ProviderManager& Application::Providers()
    {
        return m_ProviderManager;
    }
}