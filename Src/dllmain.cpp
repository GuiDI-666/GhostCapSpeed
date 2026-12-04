#include "framework.h"
#include "HardBreak.h"
#include "GameStarter.h"


HMODULE g_hModule = nullptr;

// --- 过检测：反附加措施 ---
// TLS 回调函数：它会在 DLL_PROCESS_ATTACH 之前执行
// 可以在这里进行基础的反调试检查，如果发现调试器直接静默退出
void WINAPI TlsCallback(PVOID DllHandle, DWORD Reason, PVOID Reserved)
{
    if (Reason == DLL_PROCESS_ATTACH)
    {
        if (IsDebuggerPresent())
        {
            // 发现调试器附加，直接退出进程
            ExitProcess(0);
        }
        
        BOOL isDebuggerPresent = FALSE;
        CheckRemoteDebuggerPresent(GetCurrentProcess(), &isDebuggerPresent);
        if (isDebuggerPresent)
        {
            ExitProcess(0);
        }
    }
}

// 注册 TLS 回调
#pragma section(".CRT$XLB", read)
__declspec(allocate(".CRT$XLB")) PIMAGE_TLS_CALLBACK pTlsCallback = TlsCallback;

namespace
{
    std::atomic<bool> g_isTargetProcess{ false };
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD dwReason, LPVOID lpReserved)
{
	switch (dwReason)
	{
		case DLL_PROCESS_ATTACH:
		{
			g_hModule = hModule;
            if (GameStarter::IsTargetGameRunning(XORSTR(L"GameApp.exe"), XORSTR(L"GAMEAPP"))) {
                g_isTargetProcess.store(true, std::memory_order_release);
                GameStarter::GetInstance().Start();
            } else {
                DisableThreadLibraryCalls(hModule);
            }
			break;
		}
		case DLL_THREAD_ATTACH:
		{
			if (g_isTargetProcess.load(std::memory_order_acquire)) {
				HardBreak::ApplyToCurrentThreadIfInstalled();
			}
			break;
		}
		case DLL_PROCESS_DETACH:
		{
			if (lpReserved == nullptr) {
				GameStarter::GetInstance().Stop();
			}
			break;
		}
		default:
			break;
	}

	return TRUE;
}