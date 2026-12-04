#ifndef __HARDBREAK_H__
#define __HARDBREAK_H__

#include "framework.h"
#include <functional>

#include <deque>

class HardBreak : public CSingleton<HardBreak>
{
    friend class CSingleton<HardBreak>;
private:
    using BreakpointCallback = void(*)(CONTEXT&);

public:
    // 安装一个硬件断点到指定地址
    bool Install(void* targetAddress, BreakpointCallback callback);
    // 在新线程创建或线程附加时调用，确保当前线程上也安装了断点
    void OnThreadAttach();
    // 供 DllMain(DLL_THREAD_ATTACH) 使用的完全无锁快速同步路径
    static void ApplyToCurrentThreadIfInstalled() noexcept;
    // 卸载所有断点并移除 VEH
    void UnInstall();

private:
    struct HookInfo {
        std::uintptr_t targetAddr;
        std::uintptr_t id{ 0 };
        BreakpointCallback callback;
        int regIndex{ -1 };
        HookInfo(std::uintptr_t t, std::uintptr_t i, BreakpointCallback cb, int r)
            : targetAddr(t), id(i), callback(std::move(cb)), regIndex(r) {}
    };
    // VEH 入口点，用于捕获单步/断点异常
    static LONG CALLBACK VectoredHandler(_In_ PEXCEPTION_POINTERS pExceptionInfo);

    // 在指定线程上设置或清除单个硬件断点
    static bool SetHardwareBreakpoint(HANDLE threadHandle, PVOID address, int registerIndex, bool enable);

    // 内部实现：在地址上创建 Hook，返回 true 表示成功
    static bool AddHookInternal(std::uintptr_t addr, BreakpointCallback cb);
    static void RemoveHookInternalById(std::uintptr_t id);

    // 工具：遍历进程内所有线程（不包含当前线程）
    static void ForEachThreadInProcess(const std::function<void(HANDLE, DWORD)>& fn);
private:
    // VEH（Vectored Exception Handler）的句柄
    PVOID m_vectoredHandle{ nullptr };

    // 全局注册的 Hook 列表
    inline static std::vector<HookInfo> s_hooks{};

    // 四个硬件调试寄存器（DR0..DR3）的使用标志
    inline static std::array<bool, 4> s_regsInUse{ false,false,false,false };

    // 保护全局静态数据（s_hooks 与 s_regsInUse）的互斥量
    inline static std::mutex s_mutex{};

    // 原子增长的 Hook ID 生成器
    inline static std::atomic<std::uintptr_t> s_nextId{ 1 };

    // Lock-free lookup used by the exception hot path & thread attach.
    inline static std::atomic<uint8_t> s_activeMask{ 0 };
    inline static std::array<std::atomic<std::uintptr_t>, 4> s_fastAddresses{};
    inline static std::array<std::atomic<BreakpointCallback>, 4> s_fastCallbacks{};
};

#endif
