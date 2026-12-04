#include "HardBreak.h"

bool HardBreak::Install(void* targetAddress, BreakpointCallback callback)
{
    if (targetAddress == nullptr) return false;

    // 一次性注册 VEH（若尚未注册）
    if (m_vectoredHandle == nullptr)
    {
        m_vectoredHandle = AddVectoredExceptionHandler(1, &HardBreak::VectoredHandler);
        if (m_vectoredHandle == nullptr)
            throw std::runtime_error("Could not add vectored exception handler");
    }
    return AddHookInternal(reinterpret_cast<std::uintptr_t>(targetAddress), std::move(callback));
}

void HardBreak::ApplyToCurrentThreadIfInstalled() noexcept
{
    const uint8_t mask = s_activeMask.load(std::memory_order_acquire);
    if (mask == 0) return;

    CONTEXT ctx = {};
    ctx.ContextFlags = CONTEXT_DEBUG_REGISTERS;
    if (!GetThreadContext(GetCurrentThread(), &ctx)) return;

    bool updated = false;
    for (int reg = 0; reg < 4; ++reg)
    {
        if ((mask & (1u << reg)) == 0) continue;
        const std::uintptr_t addr = s_fastAddresses[reg].load(std::memory_order_acquire);
        if (addr == 0) continue;

        (&ctx.Dr0)[reg] = static_cast<DWORD_PTR>(addr);
        ctx.Dr7 |= (1ULL << (reg * 2));
        ctx.Dr7 &= ~(0b11ULL << (16 + reg * 4));
        ctx.Dr7 &= ~(0b11ULL << (18 + reg * 4));
        updated = true;
    }

    if (updated)
    {
        SetThreadContext(GetCurrentThread(), &ctx);
    }
}

void HardBreak::OnThreadAttach()
{
    ApplyToCurrentThreadIfInstalled();
}

void HardBreak::UnInstall()
{
    std::vector<std::uintptr_t> toRemove;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        for (const auto& h : s_hooks) toRemove.push_back(h.id);
    }

    for (auto id : toRemove) RemoveHookInternalById(id);

    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_hooks.clear();
        s_regsInUse = { false,false,false,false };
        s_activeMask.store(0, std::memory_order_release);
    }

    if (m_vectoredHandle != nullptr)
    {
        RemoveVectoredExceptionHandler(m_vectoredHandle);
        m_vectoredHandle = nullptr;
    }
}

// VEH: 处理单步与硬件断点事件
LONG CALLBACK HardBreak::VectoredHandler(_In_ PEXCEPTION_POINTERS pExceptionInfo)
{
    if (!pExceptionInfo || !pExceptionInfo->ExceptionRecord || !pExceptionInfo->ContextRecord)
        return EXCEPTION_CONTINUE_SEARCH;

    // 只处理单步异常（EXCEPTION_SINGLE_STEP），它会在硬件断点触发时发生
    if (pExceptionInfo->ExceptionRecord->ExceptionCode != EXCEPTION_SINGLE_STEP)
        return EXCEPTION_CONTINUE_SEARCH;

    const DWORD_PTR dr6 = pExceptionInfo->ContextRecord->Dr6;

    // dr6 的低四位指示 DR0..DR3 哪些本地断点触发
    if ((dr6 & 0xF) != 0)
    {
        for (int reg = 0; reg < 4; ++reg)
        {
            if ((dr6 & (1ULL << reg)) == 0) continue;
            const auto target = s_fastAddresses[reg].load(std::memory_order_acquire);
            if (target == 0 || pExceptionInfo->ExceptionRecord->ExceptionAddress != reinterpret_cast<PVOID>(target)) continue;

            const auto cb = s_fastCallbacks[reg].load(std::memory_order_relaxed);
            if (cb == nullptr) continue;
            try { cb(*pExceptionInfo->ContextRecord); } catch (...) {}
            return EXCEPTION_CONTINUE_EXECUTION;
        }
    }

    return EXCEPTION_CONTINUE_SEARCH;
}

bool HardBreak::SetHardwareBreakpoint(HANDLE threadHandle, PVOID address, int registerIndex, bool enable)
{
    if (registerIndex < 0 || registerIndex > 3) return false;

    CONTEXT ctx = {};
    ctx.ContextFlags = CONTEXT_DEBUG_REGISTERS;
    if (!GetThreadContext(threadHandle, &ctx)) return false;

    if (enable)
    {
        (&ctx.Dr0)[registerIndex] = reinterpret_cast<DWORD_PTR>(address);
        ctx.Dr7 |= (1ULL << (registerIndex * 2));
        ctx.Dr7 &= ~(0b11ULL << (16 + registerIndex * 4));
        ctx.Dr7 &= ~(0b11ULL << (18 + registerIndex * 4));
    } else
    {
        (&ctx.Dr0)[registerIndex] = 0;
        ctx.Dr7 &= ~(1ULL << (registerIndex * 2));
    }

    return SetThreadContext(threadHandle, &ctx) != 0;
}

void HardBreak::ForEachThreadInProcess(const std::function<void(HANDLE, DWORD)>& fn)
{
    const DWORD pid = GetCurrentProcessId();
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snap == INVALID_HANDLE_VALUE) return;

    THREADENTRY32 te = {};
    te.dwSize = sizeof(te);
    if (Thread32First(snap, &te))
    {
        do
        {
            if (te.th32OwnerProcessID == pid && te.th32ThreadID != GetCurrentThreadId())
            {
                HANDLE hThread = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_SET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, te.th32ThreadID);
                if (hThread)
                {
                    fn(hThread, te.th32ThreadID);
                    CloseHandle(hThread);
                }
            }
            te.dwSize = sizeof(te);
        } while (Thread32Next(snap, &te));
    }
    CloseHandle(snap);
}

bool HardBreak::AddHookInternal(std::uintptr_t addr, BreakpointCallback cb)
{
    std::lock_guard<std::mutex> lock(s_mutex);

    int avail = -1;
    for (int i = 0; i < 4; ++i) if (!s_regsInUse[i]) { avail = i; break; }
    if (avail == -1) return false;

    std::uintptr_t id = static_cast<std::uintptr_t>(s_nextId.fetch_add(1, std::memory_order_relaxed));

    s_hooks.emplace_back(addr, id, cb, avail);
    s_regsInUse[avail] = true;
    // 先发布回调，再通过 release 语义发布目标地址与活动掩码。
    s_fastCallbacks[avail].store(cb, std::memory_order_relaxed);
    s_fastAddresses[avail].store(addr, std::memory_order_release);
    s_activeMask.fetch_or(static_cast<uint8_t>(1u << avail), std::memory_order_release);

    // 在其他线程上安装断点（复用 SetHardwareBreakpoint 以减少重复代码）
    ForEachThreadInProcess([&](HANDLE hThread, DWORD) {
        if (SuspendThread(hThread) != (DWORD)-1)
        {
            SetHardwareBreakpoint(hThread, reinterpret_cast<PVOID>(addr), avail, true);
            ResumeThread(hThread);
        }
                           });

    // 当前线程也设置
    SetHardwareBreakpoint(GetCurrentThread(), reinterpret_cast<PVOID>(addr), avail, true);

    return true;
}

void HardBreak::RemoveHookInternalById(std::uintptr_t id)
{
    std::uintptr_t addr = 0; int reg = -1;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        auto it = std::find_if(s_hooks.begin(), s_hooks.end(), [&](const HookInfo& h) { return h.id == id; });
        if (it == s_hooks.end()) return;
        addr = it->targetAddr; reg = it->regIndex;
        s_hooks.erase(it);
        s_regsInUse[reg] = false;
        // 先撤回活动掩码与地址，阻止新线程或 VEH 继续消费该槽位。
        s_activeMask.fetch_and(static_cast<uint8_t>(~(1u << reg)), std::memory_order_acq_rel);
        s_fastAddresses[reg].store(0, std::memory_order_release);
    }

    if (reg == -1) return;

    // 清理其他线程（使用 SetHardwareBreakpoint 统一接口）
    ForEachThreadInProcess([&](HANDLE hThread, DWORD) {
        if (SuspendThread(hThread) != (DWORD)-1)
        {
            SetHardwareBreakpoint(hThread, nullptr, reg, false);
            ResumeThread(hThread);
        }
                           });

    // 当前线程清理
    SetHardwareBreakpoint(GetCurrentThread(), reinterpret_cast<PVOID>(addr), reg, false);
    s_fastCallbacks[reg].store(nullptr, std::memory_order_relaxed);
}
