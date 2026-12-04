#pragma once

#include "framework.h"

class SettingsWindow : public CSingleton<SettingsWindow>
{
    friend class CSingleton<SettingsWindow>;

public:
    void Start();
    void Stop();

private:
    ~SettingsWindow() { Stop(); }

    void ThreadProc();
    static LRESULT CALLBACK WindowProc(HWND hwnd, UINT message,
        WPARAM wParam, LPARAM lParam);

    std::thread m_thread;
    std::atomic_bool m_running{ false };
    std::atomic<HWND> m_hwnd{ nullptr };
};
