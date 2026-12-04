#include "LuaExecutor.h"
#include "Filer.h"
#include "Offsets.h"

namespace
{
    using LuaCallFn = __int64(__fastcall*)(
        uintptr_t context,
        const char* script,
        int scriptLength,
        const char* command,
        int flags);

    bool InvokeLua(LuaCallFn call, uintptr_t context,
        const char* script, int scriptLength)
    {
        __try {
            call(context, script, scriptLength, "dostring", 0);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
}

bool LuaExecutor::Execute(const std::string& scriptUtf8)
{
    if (scriptUtf8.empty()) {
        Logger::Out("[Lua] empty script");
        return false;
    }

    const std::string scriptGbk = ToGbkBytesBestEffort(scriptUtf8);
    if (scriptGbk.empty() || scriptGbk.size() > static_cast<size_t>(INT_MAX)) {
        Logger::Out("[Lua] invalid script length=%llu",
            static_cast<unsigned long long>(scriptUtf8.size()));
        return false;
    }

    const HMODULE topKart = GetModuleHandleW(L"Top-Kart.dll");
    if (topKart == nullptr) {
        Logger::Out("[Lua] Top-Kart.dll not loaded");
        return false;
    }

    const uintptr_t base = reinterpret_cast<uintptr_t>(topKart);
    GHOST_VMP_BEGIN("Ghost.LuaAddressResolve");
    const bool luaCallValid = GameOffsets::Matches(base,
        GameOffsets::TopKart::kLuaCall,
        GameOffsets::TopKart::kLuaCallSignature);
    const uintptr_t context = rw::Read<uintptr_t>(
        base + GameOffsets::TopKart::kLuaContext);
    const auto call = reinterpret_cast<LuaCallFn>(
        base + GameOffsets::TopKart::kLuaCall);
    GHOST_VMP_END();
    if (!luaCallValid) {
        Logger::Out("[%u] Lua call signature mismatch", GameOffsets::kGameBuild);
        return false;
    }
    if (context == 0) {
        Logger::Out("[Lua] context not initialized addr=0x%p",
            reinterpret_cast<void*>(base +
                GameOffsets::TopKart::kLuaContext));
        return false;
    }

    const bool ok = InvokeLua(call, context, scriptGbk.data(),
        static_cast<int>(scriptGbk.size()));
    Logger::Out("[Lua] execute ok=%d context=0x%p length=%d",
        ok ? 1 : 0, reinterpret_cast<void*>(context),
        static_cast<int>(scriptGbk.size()));
    return ok;
}
