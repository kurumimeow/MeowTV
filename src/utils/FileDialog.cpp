#include "FileDialog.hpp"
#include "../renderer/Window.hpp"
#include <commdlg.h>
#include <string_view>
#include <utility>
#include <vector>

#pragma comment(lib, "Comdlg32.lib")

namespace MeowTV
{
    namespace
    {
        std::string WideToUtf8(std::wstring_view text)
        {
            if (text.empty())
                return {};

            const int size = WideCharToMultiByte(
                CP_UTF8,
                0,
                text.data(),
                static_cast<int>(text.size()),
                nullptr,
                0,
                nullptr,
                nullptr);

            if (size <= 0)
                return {};

            std::string utf8(static_cast<std::size_t>(size), '\0');

            WideCharToMultiByte(
                CP_UTF8,
                0,
                text.data(),
                static_cast<int>(text.size()),
                utf8.data(),
                size,
                nullptr,
                nullptr);

            return utf8;
        }

        std::optional<std::string> OpenSubtitleDialog(HWND owner)
        {
            constexpr wchar_t filter[] =
                L"Subtitle Files ("
                L"*.srt;*.ass;*.ssa;*.vtt;*.sub;*.idx;*.sup;*.pgs;"
                L"*.smi;*.sami;*.sbv;*.scc;*.lrc;*.mks;*.rt;"
                L"*.utf;*.utf8;*.utf-8;*.aqt;*.jss;*.mpl2;*.pjs;*.stl"
                L")\0"

                L"*.srt;*.ass;*.ssa;*.vtt;*.sub;*.idx;*.sup;*.pgs;"
                L"*.smi;*.sami;*.sbv;*.scc;*.lrc;*.mks;*.rt;"
                L"*.utf;*.utf8;*.utf-8;*.aqt;*.jss;*.mpl2;*.pjs;*.stl\0"

                L"All Files (*.*)\0"
                L"*.*\0";

            std::vector<wchar_t> path(32768, L'\0');

            OPENFILENAMEW dialog{};
            dialog.lStructSize = sizeof(dialog);
            dialog.hwndOwner = owner;
            dialog.lpstrFilter = filter;
            dialog.nFilterIndex = 1;
            dialog.lpstrFile = path.data();
            dialog.nMaxFile = static_cast<DWORD>(path.size());
            dialog.lpstrTitle = L"Open subtitle";
            dialog.Flags =
                OFN_EXPLORER |
                OFN_FILEMUSTEXIST |
                OFN_PATHMUSTEXIST |
                OFN_NOCHANGEDIR;

            if (!GetOpenFileNameW(&dialog))
                return std::nullopt;

            return WideToUtf8(path.data());
        }
    }

    bool FileDialog::OpenSubtitle(Window& window)
    {
        bool expected = false;

        if (!m_Open.compare_exchange_strong(expected, true, std::memory_order_acq_rel))
        {
            return false;
        }

        const HWND mainOwner = window.Handle();
        HWND owner = mainOwner;

        if (!owner)
        {
            m_Open.store(false, std::memory_order_release);
            return false;
        }

        // The ordinary Window HWND is not necessarily the window the user is
        // interacting with. Fullscreen and PiP are Dear ImGui platform HWNDs,
        // so owning the common dialog by the main HWND can place it underneath
        // the active playback window. Prefer the foreground window when it
        // belongs to this process; that makes the file picker modal to the
        // actual presentation that opened it and restores focus there on close.
        if (const HWND foreground = GetForegroundWindow(); foreground && IsWindow(foreground))
        {
            DWORD processId = 0;
            GetWindowThreadProcessId(foreground, &processId);

            if (processId == GetCurrentProcessId())
                owner = foreground;
        }

        {
            std::scoped_lock lock(m_ResultMutex);
            m_Result.reset();
        }

        // Run the blocking common dialog on Window's Win32 thread instead of
        // blocking the independent render thread. The selected owner may be a
        // secondary ImGui platform HWND; input queues are already attached by
        // ImGuiViewportBackend, so Windows can keep modal activation/focus with
        // the fullscreen/PiP presentation that opened the dialog.
        window.PostAction(
            [this, owner, mainOwner]
            {
                const HWND dialogOwner = IsWindow(owner) ? owner : mainOwner;

                auto result = OpenSubtitleDialog(dialogOwner);

                if (result)
                {
                    std::scoped_lock lock(m_ResultMutex);
                    m_Result = std::move(result);
                }

                m_Open.store(false, std::memory_order_release);
            });

        return true;
    }

    bool FileDialog::IsOpen() const
    {
        return m_Open.load(std::memory_order_acquire);
    }

    std::optional<std::string> FileDialog::TakeResult()
    {
        std::scoped_lock lock(m_ResultMutex);

        if (!m_Result)
            return std::nullopt;

        auto result = std::move(m_Result);
        m_Result.reset();
        return result;
    }
}
