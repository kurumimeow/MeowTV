#pragma once
#include "../commands/Command.hpp"
#include "../core/TaskSystem.hpp"
#include "../tasks/ImageDownloadTask.hpp"
#include "../frontend/Frontend.hpp"
#include "../profiles/ProfileManager.hpp"
#include "../profiles/ProfileModel.hpp"
#include "../providers/ProviderManager.hpp"
#include "../renderer/Renderer.hpp"
#include "../workspace/Workspace.hpp"
#include <deque>
#include <memory>
#include <string>
#include <unordered_set>
#include <string_view>

namespace MeowTV
{
    class Media;

    class Application
    {
    public:
        Application();

        bool Initialize();
        void Run();
        void Shutdown();

        void RefreshAsync();
        void ClearWorkspaceAsync();

        void PlayAsync();
        void PlayAsync(const std::shared_ptr<Media>& media);
        bool ReplayAsync();

        void LoadChildrenAsync();
        void LoadSearchChildrenAsync();
        void SearchAsync(std::string_view query);
        void LoadGuideEPGAsync();
        void LoadGuideChannelExtendedEPGAsync();
		void LoadSelectedDetailsAsync();

        void DownloadImageAsync(std::string url);
        bool GetDownloadedImage(std::string_view url, DownloadedImage& image) const;

        BrowserTree& Tree();
        BrowserModel& Browser();

        SearchModel& Search();
        const SearchModel& Search() const;

        MediaLibrary& Library();

        ProfileManager& Profiles();
        ProfileModel& ProfileSelection();

        Renderer& GetRenderer();

		Command& Commands();
		const Command& Commands() const;

        PlaybackModel& Playback();
        const PlaybackModel& Playback() const;

        IPlayer& Player();
        const IPlayer& Player() const;

        TaskSystem& Tasks();
        const TaskSystem& Tasks() const;

        bool IsRefreshing() const;
        void SetRefreshing(bool refreshing);

        bool IsLoading() const;
        bool IsCancellingLoading() const;
        std::string_view LoadingText() const;

        void CancelLoading();
        void BeginLoading(std::shared_ptr<IBackgroundTask> task, std::string text);
        void EndLoading(const IBackgroundTask& task);

        Workspace& GetWorkspace();
        ProviderManager& Providers();

    private:
        struct RunState;

        void RenderLoop(RunState& state);
        void RunFrame();
        void UpdatePlayback();
        void OnImageDownloaded(DownloadedImage image);

        Renderer m_Renderer;
        Workspace m_Workspace;

        ProfileManager m_ProfileManager;
        ProfileModel m_ProfileModel;

        ProviderManager m_ProviderManager;

        Frontend m_Frontend;
        Command m_Command;

        TaskSystem m_Tasks;
        bool m_Refreshing = false;

        std::shared_ptr<IBackgroundTask> m_LoadingTask;
        std::string m_LoadingText;

        std::unordered_set<std::string> m_ImageDownloadsInProgress;
        std::deque<DownloadedImage> m_CompletedImageDownloads;
    };
}