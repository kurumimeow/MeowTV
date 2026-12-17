#include "GuideModel.hpp"
#include "../media/Media.hpp"
#include "../providers/data/ProviderData.hpp"
#include <string>
#include <unordered_set>
#include <utility>

namespace MeowTV
{
    namespace
    {
        std::string GetEPGChannelId(const Media& media)
        {
            if (!media.ProviderData)
                return {};

            const auto& data = *media.ProviderData;

            switch (media.Provider)
            {
            case ProviderType::MAG:
                return data.Value<std::string>("id", "");

            case ProviderType::Xtream:
                return data.Value<std::string>("stream_id", "");

            case ProviderType::M3U:
            {
                auto channelId = data.Value<std::string>("tvg-id", "");
                if (channelId.empty())
                    channelId = data.Value<std::string>("id", "");
                return channelId;
            }
            }

            return {};
        }
    }

    GuideModel::GuideModel(const BrowserTree& source) :
        m_Source(source),
        m_Browser(m_Tree)
    {
    }

    BrowserTree& GuideModel::Tree()
    {
        return m_Tree;
    }

    const BrowserTree& GuideModel::Tree() const
    {
        return m_Tree;
    }

    BrowserModel& GuideModel::Browser()
    {
        return m_Browser;
    }

    const BrowserModel& GuideModel::Browser() const
    {
        return m_Browser;
    }

    std::unique_ptr<EPGModel> GuideModel::Reset()
    {
        // Detach the old data immediately so the Guide becomes empty, but do
        // not destroy a potentially large EPG on the render thread. The caller
        // can transfer the returned model to the background load task.
        auto previousEPG = std::move(m_EPG);
        if (previousEPG)
            previousEPG->SetChangeCallback({});

        if (m_OnEPGChanged)
            m_OnEPGChanged(nullptr);

        SyncChannels();
        return previousEPG;
    }

    GuideModel::RetiredData GuideModel::Detach()
    {
        RetiredData previous;
        previous.EPG = std::move(m_EPG);

        if (previous.EPG)
            previous.EPG->SetChangeCallback({});

        if (m_OnEPGChanged)
            m_OnEPGChanged(nullptr);

        previous.Tree = m_Tree.Detach();
        m_Browser.Select(m_Tree.Root());

        return previous;
    }

    void GuideModel::SyncChannels()
    {
        // Check whether Browser's current live-channel set is already
        // represented. Refresh should not destroy and recreate every Guide
        // node when the channel list has not changed.
        std::unordered_set<const LibraryItem*> currentChannels;
        currentChannels.reserve(m_Tree.Nodes().size());

        for (const auto& node : m_Tree.Nodes())
        {
            if (!node || !node->Item ||
                node->Item->ItemType() != LibraryItemType::Media)
            {
                continue;
            }

            const auto media =
                std::static_pointer_cast<Media>(node->Item);

            if (media->Type == MediaType::Live)
                currentChannels.insert(node->Item.get());
        }

        bool channelsMatch = true;
        std::size_t sourceChannelCount = 0;

        for (const auto& node : m_Source.Nodes())
        {
            if (!node || !node->Item ||
                node->Item->ItemType() != LibraryItemType::Media)
            {
                continue;
            }

            const auto media =
                std::static_pointer_cast<Media>(node->Item);

            if (media->Type != MediaType::Live)
                continue;

            ++sourceChannelCount;
            if (!currentChannels.contains(node->Item.get()))
                channelsMatch = false;
        }

        if (channelsMatch && sourceChannelCount == currentChannels.size())
        {
            m_Browser.Select(m_Tree.Root());
            return;
        }

        // The set changed (for example, Browser loaded a new live category).
        // Rebuild only in that case, never just because EPG was refreshed.
        m_Tree.Clear();

        for (const auto& node : m_Source.Nodes())
        {
            if (!node || !node->Item ||
                node->Item->ItemType() != LibraryItemType::Media)
            {
                continue;
            }

            const auto media =
                std::static_pointer_cast<Media>(node->Item);

            if (media->Type == MediaType::Live)
                m_Tree.CreateNode(m_Tree.Root(), node->Item);
        }

        m_Browser.Select(m_Tree.Root());
    }

    void GuideModel::SetEPG(EPGModel epg)
    {
        // The incoming model was built by a provider task. It should not
        // notify the Guide until it becomes the active model.
        epg.SetChangeCallback({});

        // Extended EPG requests may complete while the full refresh is in
        // progress. Preserve those entries before replacing the active model.
        if (m_EPG)
            epg.Merge(*m_EPG);

        m_EPG = std::make_unique<EPGModel>(std::move(epg));
        ConnectEPGCallback();

        // A null media means the entire model was replaced.
        if (m_OnEPGChanged)
            m_OnEPGChanged(nullptr);
    }

    void GuideModel::SetEPGChangeCallback(GuideModel::EPGChangeCallback callback)
    {
        m_OnEPGChanged = std::move(callback);
        ConnectEPGCallback();
    }

    void GuideModel::ConnectEPGCallback()
    {
        if (!m_EPG)
            return;

        // EPGModel reports provider channel IDs. Translate those into the
        // corresponding Media object before notifying the Guide view.
        m_EPG->SetChangeCallback(
            [this](std::string_view channelId)
            {
                HandleEPGModelChanged(channelId);
            });
    }

    void GuideModel::HandleEPGModelChanged(std::string_view channelId)
    {
        if (!m_OnEPGChanged)
            return;

        // A missing channel ID signals a full reset/replacement.
        if (channelId.empty())
        {
            m_OnEPGChanged(nullptr);
            return;
        }

        for (const auto& node : m_Tree.Nodes())
        {
            if (!node || !node->Item ||
                node->Item->ItemType() != LibraryItemType::Media)
            {
                continue;
            }

            const auto& media = *static_cast<const Media*>(node->Item.get());

            if (media.Type != MediaType::Live)
                continue;

            if (GetEPGChannelId(media) == channelId)
            {
                m_OnEPGChanged(&media);
                return;
            }
        }

        // The changed channel is not in the Guide's current snapshot. Let the
        // view recalculate its bounds and cached rows rather than retain stale
        // data.
        m_OnEPGChanged(nullptr);
    }

    void GuideModel::MergeEPG(const Media& media, const EPGModel& epg)
    {
        const auto channelId = GetEPGChannelId(media);
        if (channelId.empty())
            return;

        if (!m_EPG)
        {
            m_EPG = std::make_unique<EPGModel>();
            ConnectEPGCallback();
        }

        m_EPG->MergeChannel(channelId, epg);
    }

    const std::vector<std::shared_ptr<EPGProgram>>*
        GuideModel::GetPrograms(const Media& media) const
    {
        const auto channelId = GetEPGChannelId(media);
        if (channelId.empty() || !m_EPG)
            return nullptr;

        return m_EPG->Get(channelId);
    }

    std::vector<std::shared_ptr<EPGProgram>>
        GuideModel::GetCurrentPrograms(const Media& media) const
    {
        const auto channelId = GetEPGChannelId(media);
        if (channelId.empty() || !m_EPG)
            return {};

        return m_EPG->GetCurrent(channelId);
    }

    bool GuideModel::GetTimeBounds(std::int64_t& start, std::int64_t& end) const
    {
        if (!m_EPG)
        {
            start = 0;
            end = 0;
            return false;
        }

        return m_EPG->GetTimeBounds(start, end);
    }

    bool GuideModel::HasEPG() const
    {
        return static_cast<bool>(m_EPG);
    }
}
