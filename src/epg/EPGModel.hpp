#pragma once
#include "EPGProgram.hpp"
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace MeowTV
{
    class EPGModel
    {
    public:
        // Empty channelId means that the entire model changed.
        using ChangeCallback = std::function<void(std::string_view channelId)>;

        void SetChangeCallback(ChangeCallback callback);
        void Clear();
        void Merge(const EPGModel& other);
        bool MergeChannel(std::string_view channelId, const EPGModel& other);

        void Add(std::string_view channelId, std::shared_ptr<EPGProgram> program);
        const std::vector<std::shared_ptr<EPGProgram>>* Get(std::string_view channelId) const;
        std::vector<std::shared_ptr<EPGProgram>> GetCurrent(std::string_view channelId) const;
        bool GetTimeBounds(std::int64_t& start, std::int64_t& end) const;
        
    private:
        //bool IsEmpty() const;
        void NotifyChanged(std::string_view channelId) const;
        static bool SameProgram(const EPGProgram& left, const EPGProgram& right);
        void UpdateTimeBounds(const EPGProgram& program);

    private:
        std::unordered_map<std::string, std::vector<std::shared_ptr<EPGProgram>>> m_Programs;
        std::int64_t m_EarliestStart = 0;
        std::int64_t m_LatestStop = 0;
        ChangeCallback m_OnChanged;
    };
}
