#ifndef __GAMESTARTER_H__
#define __GAMESTARTER_H__

#include "framework.h"

class GameStarter : public CSingleton<GameStarter>
{
    friend class CSingleton<GameStarter>;
    private:
    ~GameStarter() { Stop(); }

    private:
    std::thread s_Thread;
    std::atomic<bool> s_Running{ false };
    HWND s_hWnd{ nullptr };
    static std::wstring s_className;

    private:
    void ThreadProc();
    static std::wstring GetGameName();

    public:
    void Start();
    void Stop();
    HWND GetHWND() { return s_hWnd; }
    static bool IsTargetGameRunning(const std::wstring& targetName, const std::wstring& className);
};

#endif
