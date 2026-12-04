#include "GameStarter.h"

#include "GameSDK.h"
#include "HardBreak.h"

#include "PacketData.h"
#include "Filer.h"
#include "Cofig.h"
#include <winternl.h> // 需要用到 PEB 结构
#if defined(VMP_DEBUG)
#include "VMProtectSDK.h"
#endif
#include "SettingsWindow.h"
#include "Offsets.h"



extern HMODULE g_hModule;
std::wstring GameStarter::s_className;

// 获取当前进程的 PEB 结构体指针
static PPEB GetPEB()
{
#ifdef _WIN64
    return (PPEB)__readgsqword(0x60);
#else
    return (PPEB)__readfsdword(0x30);
#endif
}

// 定义我们需要用到的 LDR_DATA_TABLE_ENTRY 结构
// winternl.h 中的定义可能不完整，因此在这里补充完整定义
typedef struct _MY_LDR_DATA_TABLE_ENTRY {
    LIST_ENTRY InLoadOrderLinks;
    LIST_ENTRY InMemoryOrderLinks;
    LIST_ENTRY InInitializationOrderLinks;
    PVOID DllBase;
    PVOID EntryPoint;
    ULONG SizeOfImage;
    UNICODE_STRING FullDllName;
    UNICODE_STRING BaseDllName;
} MY_LDR_DATA_TABLE_ENTRY, *PMY_LDR_DATA_TABLE_ENTRY;

static void UnlinkListEntry(PLIST_ENTRY entry)
{
    if (entry && entry->Blink && entry->Flink) {
        entry->Blink->Flink = entry->Flink;
        entry->Flink->Blink = entry->Blink;
        entry->Flink = entry;
        entry->Blink = entry;
    }
}

void GameStarter::ThreadProc()
{
    if (g_hModule) {
        // --- 过检测：擦除 PEB 模块链中的当前 DLL 特征 (隐藏 DLL) ---
        // 通过断开 Ldr 中 InLoadOrderModuleList, InMemoryOrderModuleList, InInitializationOrderModuleList 的链表指针
        // 使得工具(如 Process Explorer / CE / 游戏保护) 遍历模块列表时找不到这个 dll。
        PPEB peb = GetPEB();
        if (peb && peb->Ldr)
        {
            PLIST_ENTRY pListHead = &peb->Ldr->InMemoryOrderModuleList;
            PLIST_ENTRY pListEntry = pListHead->Flink;
            while (pListEntry && pListEntry != pListHead)
            {
                PMY_LDR_DATA_TABLE_ENTRY pMod = CONTAINING_RECORD(pListEntry, MY_LDR_DATA_TABLE_ENTRY, InMemoryOrderLinks);
                if (pMod->DllBase == g_hModule)
                {
                    UnlinkListEntry(&pMod->InLoadOrderLinks);
                    UnlinkListEntry(&pMod->InMemoryOrderLinks);
                    UnlinkListEntry(&pMod->InInitializationOrderLinks);
                    break;
                }
                pListEntry = pListEntry->Flink;
            }
        }

        // 1. 获取"我的文档"目录路径
        char myDocPath[MAX_PATH] = { 0 };
        // CSIDL_MYDOCUMENTS 表示"我的文档"文件夹，SHGFP_TYPE_CURRENT 获取当前实际路径
        HRESULT hr = SHGetFolderPathA(NULL, CSIDL_MYDOCUMENTS, NULL, SHGFP_TYPE_CURRENT, myDocPath);
        if (FAILED(hr)) {
            // 容错：如果获取我的文档失败，降级使用DLL所在目录（避免程序崩溃）
            char dllPath[MAX_PATH];
            GetModuleFileNameA(g_hModule, dllPath, MAX_PATH);
            std::string fallbackPath(dllPath);
            fallbackPath = fallbackPath.substr(0, fallbackPath.find_last_of("\\/"));
            strcpy_s(myDocPath, MAX_PATH, fallbackPath.c_str());
        }

        // 2. 拼接配置文件完整路径（用户文档目录\GhostCapSpeed.ini）
        std::string configPath = std::string(myDocPath) + "\\GhostCapSpeed.ini";

        Config::GetInstance().Install(configPath);
        LoadConfig();
        SettingsWindow::GetInstance().Start();
    }

    while (s_Running) {
        HWND hwnd = FindWindowW(s_className.c_str(), nullptr);
        if (hwnd && IsWindow(hwnd)) {
            s_hWnd = hwnd;

            Modules::GetInstance().Install({ XORSTR(L"Top-Kart.dll"), XORSTR(L"Network.dll") }, &s_Running);
            if (!s_Running) break;
            const uintptr_t networkBase = Modules::GetInstance().GetModuleBase(1);
            if (networkBase == 0) break;

            GHOST_VMP_BEGIN("Ghost.HookAddressResolve");
            const uintptr_t HookSendAddr =
                networkBase + GameOffsets::Network::kSendHook;
            const uintptr_t HookRecvAddr =
                networkBase + GameOffsets::Network::kReceiveHook;
            const bool sendAddressValid = GameOffsets::Matches(networkBase,
                GameOffsets::Network::kSendHook,
                GameOffsets::Network::kSendHookSignature);
            const bool receiveAddressValid = GameOffsets::Matches(networkBase,
                GameOffsets::Network::kReceiveHook,
                GameOffsets::Network::kReceiveHookSignature);
            GHOST_VMP_END();

            if (!receiveAddressValid ||
                !HardBreak::GetInstance().Install(
                    reinterpret_cast<void*>(HookRecvAddr), RecvHandler)) {
                Logger::Out("[%u] receive hook signature/install failed", GameOffsets::kGameBuild);
            }
            if (!sendAddressValid ||
                !HardBreak::GetInstance().Install(
                    reinterpret_cast<void*>(HookSendAddr), SendHandler)) {
                Logger::Out("[%u] send hook signature/install failed", GameOffsets::kGameBuild);
            }
            // The second receive hook only captures raw packet logs.
            const bool pvpSendHook = GameOffsets::Matches(networkBase,
                GameOffsets::Network::kPvpSendHook, GameOffsets::Network::kPvpSendHookSignature) &&
                HardBreak::GetInstance().Install(reinterpret_cast<void*>(networkBase +
                    GameOffsets::Network::kPvpSendHook), SendHandler);
            Logger::Out("[GemRoute-v3] pvpSendHook=%u rva=0x%llX",
                pvpSendHook ? 1u : 0u, static_cast<uint64_t>(GameOffsets::Network::kPvpSendHook));
#if _DEBUG
            const uintptr_t topBase = Modules::GetInstance().GetModuleBase(0);
            const bool topSendTrace = GameOffsets::Matches(topBase,
                GameOffsets::TopKart::kSendEntry, GameOffsets::TopKart::kSendEntrySignature) &&
                HardBreak::GetInstance().Install(reinterpret_cast<void*>(topBase +
                    GameOffsets::TopKart::kSendEntry), TraceTopSendHandler);
            // Four hardware slots: receive, normal send, PVP send, Top send trace.
            Logger::Out("[GemRoute-v3] topSendTrace=%u stoneUseTrace=0",
                topSendTrace ? 1u : 0u);
#endif

            Logger::Out(XORSTR("\xE7\xA8\x8B\xE5\xBA\x8F\xE5\x88\x9D\xE5\xA7\x8B\xE5\x8C\x96\xE5\xAE\x8C\xE6\x88\x90\x2E\x2E\x2E"));
            Logger::Out(XORSTR("\x54\x6F\x70\x4D\x6F\x64\x75\x6C\x65\x3A\x20\x30\x78\x25\x70\x2C\x20\x4E\x65\x74\x4D\x6F\x64\x75\x6C\x65\x3A\x20\x30\x78\x25\x70"),
                        Modules::GetInstance().GetModule(0),
                        Modules::GetInstance().GetModule(1));
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
}

std::wstring GameStarter::GetGameName()
{
    wchar_t path[MAX_PATH]{ 0 };
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring full(path);
    size_t lastSlash = full.find_last_of(L"\\/");
    return (lastSlash == std::wstring::npos) ? full : full.substr(lastSlash + 1);
}

bool GameStarter::IsTargetGameRunning(const std::wstring& targetName, const std::wstring& className)
{
    s_className = className;
    std::wstring name = GetGameName();
    std::wstring lowerName = name;
    std::wstring lowerTarget = targetName;
    std::transform(lowerName.begin(), lowerName.end(), lowerName.begin(), ::towlower);
    std::transform(lowerTarget.begin(), lowerTarget.end(), lowerTarget.begin(), ::towlower);
    return lowerName == lowerTarget;
}

void GameStarter::Start()
{
    if (s_Running.exchange(true)) return;

    s_Thread = std::thread([this]() { ThreadProc(); });
}

void GameStarter::Stop()
{
    if (!s_Running.exchange(false)) return;

    SettingsWindow::GetInstance().Stop();
    PacketData::StopItemDatas529();

    if (s_Thread.joinable()) {
        s_Thread.join();
    }

    HardBreak::GetInstance().UnInstall();

    s_hWnd = nullptr;
}
