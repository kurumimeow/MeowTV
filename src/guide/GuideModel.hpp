#pragma once
#include "../browser/BrowserModel.hpp"
#include "../browser/BrowserTree.hpp"
#include "../epg/EPGModel.hpp"
#include <cstdint>
#include <functional>
#include <memory>
#include <string_view>
#include <vector>


namespace MeowTV
{
    class Media;

    class GuideModel
    {
    public:
        // A null media signals a full EPG reset/replacement or a channel that
        // is not present in the Guide's current snapshot.
        using EPGChangeCallback = std::function<void(const Media*)>;

        explicit GuideModel(const BrowserTree& source);

        BrowserTree& Tree();
        const BrowserTree& Tree() const;

        BrowserModel& Browser();
        const BrowserModel& Browser() const;

        struct RetiredData
        {
            BrowserTree::RetiredData Tree;
            std::unique_ptr<EPGModel> EPG;
        };

        // Detaches the previous EPG and rebuilds the live-channel snapshot.
        // The returned model can be released on a background worker.
        std::unique_ptr<EPGModel> Reset();

        // Detaches the Guide's EPG and nodes so they can be released off-thread.
        RetiredData Detach();

        void SetEPG(EPGModel epg);
        void MergeEPG(const Media& media, const EPGModel& epg);
        const std::vector<std::shared_ptr<EPGProgram>>* GetPrograms(const Media& media) const;
        std::vector<std::shared_ptr<EPGProgram>> GetCurrentPrograms(const Media& media) const;
        bool GetTimeBounds(std::int64_t& start, std::int64_t& end) const;
        void SetEPGChangeCallback(EPGChangeCallback callback);
        bool HasEPG() const;

    private:
        void SyncChannels();
        void ConnectEPGCallback();
        void HandleEPGModelChanged(std::string_view channelId);

        const BrowserTree& m_Source;
        BrowserTree m_Tree;
        BrowserModel m_Browser;
        std::unique_ptr<EPGModel> m_EPG;
        EPGChangeCallback m_OnEPGChanged;
    };
}
