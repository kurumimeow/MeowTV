#pragma once
#include <concepts>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace MeowTV
{
    class Item
    {
    public:
        virtual ~Item() = default;

        virtual void Draw() = 0;
        virtual bool CanDraw() const;
    };

    class Page final
    {
    public:
        explicit Page(std::string title = {});

        template <typename T, typename... Args>
            requires std::derived_from<T, Item>
        T& Add(Args&&... args)
        {
            auto item = std::make_unique<T>(std::forward<Args>(args)...);
            T& result = *item;
            m_Items.emplace_back(std::move(item));
            return result;
        }

        void Draw();
        const std::string& Title() const noexcept;

    private:
        std::string m_Title;
        std::vector<std::unique_ptr<Item>> m_Items;
    };

    class Group final : public Item
    {
    public:
        explicit Group(std::string title = {});

        template <typename T, typename... Args>
            requires std::derived_from<T, Item>
        T& Add(Args&&... args)
        {
            auto item = std::make_unique<T>(std::forward<Args>(args)...);
            T& result = *item;
            m_Items.emplace_back(std::move(item));
            return result;
        }

        void Draw() override;

    private:
        std::string m_Title;
        std::vector<std::unique_ptr<Item>> m_Items;
    };

    class MenuItem final : public Item
    {
    public:
        using Action = std::function<void()>;
        using Label = std::function<std::string()>;
        using Enabled = std::function<bool()>;

        MenuItem(
            std::string label,
            Action action,
            bool showChevron = true,
            Enabled enabled = {});

        MenuItem(
            Label label,
            Action action,
            bool showChevron = true,
            Enabled enabled = {});

        void Draw() override;

    private:
        Label m_Label;
        Action m_Action;
        Enabled m_Enabled;
        bool m_ShowChevron = true;
    };

    class ChoiceItem final : public Item
    {
    public:
        using Action = std::function<void()>;
        using Selected = std::function<bool()>;
        using Enabled = std::function<bool()>;

        ChoiceItem(
            std::string label,
            Selected selected,
            Action action,
            Enabled enabled = {});

        void Draw() override;

    private:
        std::string m_Label;
        Selected m_Selected;
        Action m_Action;
        Enabled m_Enabled;
    };

    class ImGuiItem final : public Item
    {
    public:
        explicit ImGuiItem(std::function<void()> draw);

        void Draw() override;

    private:
        std::function<void()> m_Draw;
    };
}
