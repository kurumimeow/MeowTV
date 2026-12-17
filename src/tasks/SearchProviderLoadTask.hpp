#pragma once
#include "IBackgroundTask.hpp"
#include "../core/Types.hpp"
#include "../result/ProviderResult.hpp"
#include <memory>
#include <string>
#include <vector>

namespace MeowTV
{
    class Application;
    class Folder;
    class IProvider;

    class SearchProviderLoadTask final : public IBackgroundTask
    {
    public:
        SearchProviderLoadTask(
            Application& app,
            IProvider& provider,
            std::vector<ObjectId> folderIds,
            std::string query);

        void Execute() override;
        void Complete() override;

    private:
        struct LoadResult
        {
            ObjectId FolderId{};
            ProviderResult Result;
            bool Success = false;
        };

        static std::unique_ptr<Folder> SnapshotFolder(const Folder& folder);

    private:
        Application& m_App;
        IProvider& m_Provider;
        std::vector<ObjectId> m_FolderIds;
        std::vector<LoadResult> m_Results;
        std::string m_Query;
    };
}
