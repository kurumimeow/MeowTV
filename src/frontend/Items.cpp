#include "Items.hpp"
#include "UI.hpp"
#include <imgui.h>
#include <utility>

namespace MeowTV
{
    bool Item::CanDraw() const
    {
        return true;
    }

    Page::Page(std::string title) :
        m_Title(std::move(title))
    {
    }

    void Page::Draw()
    {
        for (auto& item : m_Items)
        {
            if (item && item->CanDraw())
                item->Draw();
        }
    }

    const std::string& Page::Title() const noexcept
    {
        return m_Title;
    }

    Group::Group(std::string title) :
        m_Title(std::move(title))
    {
    }

    void Group::Draw()
    {
        if (!m_Title.empty())
        {
            ImGui::TextUnformatted(m_Title.c_str());
            ImGui::Separator();
            ImGui::Spacing();
        }

        for (auto& item : m_Items)
        {
            if (item && item->CanDraw())
                item->Draw();
        }
    }

    MenuItem::MenuItem(
        std::string label,
        Action action,
        bool showChevron,
        Enabled enabled)
        : 
        MenuItem(
            [label = std::move(label)]
            {
                return label;
            },
            std::move(action),
            showChevron,
            std::move(enabled))
    {
    }

    MenuItem::MenuItem(
        Label label,
        Action action,
        bool showChevron,
        Enabled enabled)
        :
        m_Label(std::move(label)),
        m_Action(std::move(action)),
        m_Enabled(std::move(enabled)),
        m_ShowChevron(showChevron)
    {
    }

    void MenuItem::Draw()
    {
        if (!m_Label)
            return;

        const std::string label = m_Label();
        const bool enabled = !m_Enabled || m_Enabled();

        if (UI::MenuRow(
            label,
            false,
            enabled,
            false,
            m_ShowChevron))
        {
            if (m_Action)
                m_Action();
        }
    }

    ChoiceItem::ChoiceItem(
        std::string label,
        Selected selected,
        Action action,
        Enabled enabled)
        :
        m_Label(std::move(label)),
        m_Selected(std::move(selected)),
        m_Action(std::move(action)),
        m_Enabled(std::move(enabled))
    {
    }

    void ChoiceItem::Draw()
    {
        const bool enabled = !m_Enabled || m_Enabled();
        const bool selected = m_Selected && m_Selected();

        if (UI::MenuRow(
            m_Label,
            selected,
            enabled,
            false,
            false))
        {
            if (m_Action)
                m_Action();
        }
    }

    ImGuiItem::ImGuiItem(std::function<void()> draw) :
        m_Draw(std::move(draw))
    {
    }

    void ImGuiItem::Draw()
    {
        if (m_Draw)
            m_Draw();
    }
}
