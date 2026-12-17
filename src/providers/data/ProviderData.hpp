#pragma once
#include <nlohmann/json.hpp>
#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace MeowTV
{
    class ProviderData
    {
    public:
        virtual ~ProviderData() = default;

        template<typename T>
        T Value(std::string_view key, T defaultValue) const
        {
            return Value<T>(m_Data, key, std::move(defaultValue));
        }

        // Read a value from a nested JSON object using the same conversion
        // rules as the provider's top-level data, without copying that object.
        template<typename T>
        T Value(const nlohmann::json& data, std::string_view key, T defaultValue) const
        {
            if (!data.is_object())
                return defaultValue;

            const auto it = data.find(std::string(key));
            if (it == data.end())
                return defaultValue;

            if constexpr (std::is_same_v<T, std::string>)
            {
                if (it->is_string())
                    return it->get<std::string>();

                if (it->is_number_unsigned())
                    return std::to_string(it->get<std::uint64_t>());

                if (it->is_number_integer())
                    return std::to_string(it->get<std::int64_t>());

                if (it->is_number_float())
                    return it->dump();

                if (it->is_boolean())
                    return *it ? "true" : "false";

                return defaultValue;
            }
            else
            {
                return it->get<T>();
            }
        }

        template<typename T>
        T Get(std::string_view key) const
        {
            return m_Data.at(std::string(key)).get<T>();
        }

        template<typename T>
        void Set(std::string_view key, T&& value)
        {
            m_Data[std::string(key)] = std::forward<T>(value);
        }

        const nlohmann::json& Json() const
        {
            return m_Data;
        }

        nlohmann::json& Json()
        {
            return m_Data;
        }

    private:
        nlohmann::json m_Data;
    };
}
