#include "EPGModel.hpp"
#include <chrono>
#include <algorithm>
#include <utility>

namespace MeowTV
{
    void EPGModel::SetChangeCallback(ChangeCallback callback)
    {
        m_OnChanged = std::move(callback);
    }

    void EPGModel::NotifyChanged(std::string_view channelId) const
    {
        if (m_OnChanged)
            m_OnChanged(channelId);
    }

    void EPGModel::Clear()
    {
        m_Programs.clear();
        m_EarliestStart = 0;
        m_LatestStop = 0;
        NotifyChanged({});
    }

    void EPGModel::Merge(const EPGModel& other)
    {
        if (this == &other)
            return;

        // Full-guide completion may need to preserve extended programs that
        // arrived while the refresh request was running. Merge in batches so
        // each affected channel is sorted at most once.
        bool anyChanged = false;
        for (const auto& [channelId, incomingPrograms] : other.m_Programs)
        {
            if (incomingPrograms.empty())
                continue;

            auto& currentPrograms = m_Programs[channelId];
            bool needsSort = false;

            for (const auto& incoming : incomingPrograms)
            {
                if (!incoming)
                    continue;

                UpdateTimeBounds(*incoming);

                const auto existing = std::find_if(
                    currentPrograms.begin(),
                    currentPrograms.end(),
                    [&](const auto& current)
                    {
                        return current && SameProgram(*current, *incoming);
                    });

                if (existing == currentPrograms.end())
                {
                    currentPrograms.push_back(incoming);
                    needsSort = true;
                    anyChanged = true;
                    continue;
                }

                auto& current = **existing;
                if (!incoming->Id.empty() && current.Id != incoming->Id)
                {
                    current.Id = incoming->Id;
                    anyChanged = true;
                }
                if (!incoming->Name.empty() && current.Name != incoming->Name)
                {
                    current.Name = incoming->Name;
                    anyChanged = true;
                }
                if (!incoming->Description.empty() &&
                    current.Description != incoming->Description)
                {
                    current.Description = incoming->Description;
                    anyChanged = true;
                }
                if (incoming->StartTimestamp > 0 &&
                    current.StartTimestamp != incoming->StartTimestamp)
                {
                    current.StartTimestamp = incoming->StartTimestamp;
                    needsSort = true;
                    anyChanged = true;
                }
                if (incoming->StopTimestamp > 0 &&
                    current.StopTimestamp != incoming->StopTimestamp)
                {
                    current.StopTimestamp = incoming->StopTimestamp;
                    needsSort = true;
                    anyChanged = true;
                }
                if (incoming->EPGData)
                {
                    current.EPGData =
                        std::make_unique<ProviderData>(*incoming->EPGData);
                    anyChanged = true;
                }
            }

            if (needsSort)
            {
                std::sort(
                    currentPrograms.begin(),
                    currentPrograms.end(),
                    [](const auto& left, const auto& right)
                    {
                        if (!left)
                            return false;
                        if (!right)
                            return true;
                        if (left->StartTimestamp != right->StartTimestamp)
                            return left->StartTimestamp < right->StartTimestamp;
                        return left->StopTimestamp < right->StopTimestamp;
                    });
            }
        }

        // A batch merge notifies once. The Guide can rebuild its full layout
        // after a full-load result without being called once per channel.
        if (anyChanged)
            NotifyChanged({});
    }

    bool EPGModel::MergeChannel(
        std::string_view channelId,
        const EPGModel& other)
    {
        if (channelId.empty() || this == &other)
            return false;

        const auto* incomingPrograms = other.Get(channelId);
        if (!incomingPrograms || incomingPrograms->empty())
            return false;

        auto& currentPrograms = m_Programs[std::string(channelId)];
        bool changed = false;

        for (const auto& incoming : *incomingPrograms)
        {
            if (!incoming)
                continue;

            const auto existing = std::find_if(
                currentPrograms.begin(),
                currentPrograms.end(),
                [&](const auto& current)
                {
                    return current && SameProgram(*current, *incoming);
                });

            // Extended EPG is additive: preserve current entries and append
            // only programs this channel does not already contain.
            if (existing == currentPrograms.end())
            {
                currentPrograms.push_back(incoming);
                UpdateTimeBounds(*incoming);
                changed = true;
            }
        }

        if (changed)
        {
            std::sort(
                currentPrograms.begin(),
                currentPrograms.end(),
                [](const auto& left, const auto& right)
                {
                    if (!left)
                        return false;
                    if (!right)
                        return true;
                    if (left->StartTimestamp != right->StartTimestamp)
                        return left->StartTimestamp < right->StartTimestamp;
                    return left->StopTimestamp < right->StopTimestamp;
                });

            NotifyChanged(channelId);
        }

        return changed;
    }

    void EPGModel::Add(
        std::string_view channelId,
        std::shared_ptr<EPGProgram> program)
    {
        if (channelId.empty() || !program)
            return;

        auto& programs =
            m_Programs[std::string(channelId)];

        const auto existing =
            std::find_if(
                programs.begin(),
                programs.end(),
                [&](const auto& value)
                {
                    return value &&
                        SameProgram(*value, *program);
                });

        if (existing == programs.end())
        {
            programs.emplace_back(std::move(program));
            UpdateTimeBounds(*programs.back());
        }
        else
        {
            auto& current = *existing;

            if (!program->Id.empty())
                current->Id = std::move(program->Id);

            if (!program->Name.empty())
                current->Name = std::move(program->Name);

            if (!program->Description.empty())
                current->Description = std::move(program->Description);

            if (program->StartTimestamp > 0)
                current->StartTimestamp = program->StartTimestamp;

            if (program->StopTimestamp > 0)
                current->StopTimestamp = program->StopTimestamp;

            if (program->EPGData)
                current->EPGData = std::move(program->EPGData);

            UpdateTimeBounds(*current);
        }

        std::sort(
            programs.begin(),
            programs.end(),
            [](const auto& left, const auto& right)
            {
                if (!left)
                    return false;

                if (!right)
                    return true;

                if (left->StartTimestamp != right->StartTimestamp)
                    return left->StartTimestamp < right->StartTimestamp;

                return left->StopTimestamp < right->StopTimestamp;
            });

        NotifyChanged(channelId);
    }

    const std::vector<std::shared_ptr<EPGProgram>>*
        EPGModel::Get(std::string_view channelId) const
    {
        const auto it =
            m_Programs.find(std::string(channelId));

        if (it == m_Programs.end())
            return nullptr;

        return &it->second;
    }

    std::vector<std::shared_ptr<EPGProgram>>
        EPGModel::GetCurrent(std::string_view channelId) const
    {
        std::vector<std::shared_ptr<EPGProgram>> current;
        const auto* programs = Get(channelId);
        if (!programs)
            return current;

        const auto now = std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();

        for (const auto& program : *programs)
        {
            if (program &&
                program->StartTimestamp > 0 &&
                program->StopTimestamp > program->StartTimestamp &&
                program->StartTimestamp <= now &&
                now < program->StopTimestamp)
            {
                current.push_back(program);
            }
        }

        return current;
    }

    bool EPGModel::GetTimeBounds(
        std::int64_t& start,
        std::int64_t& end) const
    {
        start = m_EarliestStart;
        end = m_LatestStop;
        return start > 0 && end > start;
    }

    void EPGModel::UpdateTimeBounds(const EPGProgram& program)
    {
        if (program.StartTimestamp <= 0 ||
            program.StopTimestamp <= program.StartTimestamp)
        {
            return;
        }

        if (m_EarliestStart == 0 || program.StartTimestamp < m_EarliestStart)
            m_EarliestStart = program.StartTimestamp;

        if (program.StopTimestamp > m_LatestStop)
            m_LatestStop = program.StopTimestamp;
    }

    //bool EPGModel::IsEmpty() const
    //{
    //    return m_Programs.empty();
    //}

    bool EPGModel::SameProgram(
        const EPGProgram& left,
        const EPGProgram& right)
    {
        if (!left.Id.empty() && !right.Id.empty())
            return left.Id == right.Id;

        return left.StartTimestamp == right.StartTimestamp;
    }
}
