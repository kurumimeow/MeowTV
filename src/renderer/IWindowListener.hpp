#pragma once
#include <Windows.h>

namespace MeowTV
{
    class IWindowListener
    {
    public:
        virtual ~IWindowListener() = default;

        virtual bool OnWindowMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, LRESULT& result) = 0;
    };
}