#include "framework.h"
#include <vector>
#include <algorithm>
#include <unordered_map>
#include <string>
#include "Struct.h"
#include "PacketData.h"
#include "Modules.hpp"
#include "Filer.h"
#if defined(VMP_DEBUG)
#include "VMProtectSDK.h"
#endif
#include "ReceiveCall.h"
#include "MessageInterceptor.h"
#include "Offsets.h"


namespace {
    std::atomic<uint64_t> g_kickTraceSequence{};
    std::atomic<uint64_t> g_lastReport123{}, g_lastGem909{}, g_lastGem911{};
    std::atomic<uint64_t> g_lastTop909{}, g_lastTop911{}, g_lastStoneUse{};

    void TraceKickNotification(uint16_t id, uintptr_t address, uint32_t length)
    {
        if (!PacketData::hasLogSwitch.load(std::memory_order_relaxed) || (id != 702 && id != 460)) return;
        const auto now = GetTickCount64();
        Logger::Out("[GemRoute-v2] tick=%llu recv=%u lastTop909=%llu lastTop911=%llu lastStoneUse=%llu",
            now, id, g_lastTop909.load(), g_lastTop911.load(), g_lastStoneUse.load());
        Logger::Out("[KickTrace-v1] seq=%llu tick=%llu thread=%lu direction=recv id=%u length=%u lastSendHook123=%llu lastSendHook909=%llu lastSendHook911=%llu",
            ++g_kickTraceSequence, now, GetCurrentThreadId(), id, length,
            g_lastReport123.load(), g_lastGem909.load(), g_lastGem911.load());
        const auto bytes = rw::ReadBytes(address, (std::min)(size_t{0xD0}, static_cast<size_t>(length)));
        if (id == 702 && bytes.size() >= 7) {
            uint32_t uin = 0;
            int16_t reason = 0;
            std::memcpy(&uin, bytes.data(), 4);
            std::memcpy(&reason, bytes.data() + 4, 2);
            const size_t count = (std::min)(static_cast<size_t>(bytes[6]), bytes.size() - 7);
            const std::string text(reinterpret_cast<const char*>(bytes.data() + 7), count);
            Logger::Out("[KickReason702] uin=%u reasonId=%d reasonLength=%u reasonRaw=%s",
                uin, static_cast<int>(reason), bytes[6], text.c_str());
        }
        std::string hex;
        hex.reserve(bytes.size() * 3);
        constexpr char digits[] = "0123456789ABCDEF";
        for (const auto byte : bytes) {
            hex += digits[byte >> 4]; hex += digits[byte & 15]; hex += ' ';
        }
        Logger::Out("[KickPayload] id=%u captured=%u hex=%s", id,
            static_cast<unsigned>(bytes.size()), hex.c_str());
    }
}

// Diagnostic entry breakpoints: use RF to execute the original instruction.
// No arguments, packet fields, return values or control flow are replaced.
void TraceStoneUseHandler(CONTEXT& ctx)
{
    ctx.EFlags |= 0x10000;
    if (!PacketData::hasLogSwitch.load(std::memory_order_relaxed)) return;
    const auto now = GetTickCount64();
    g_lastStoneUse.store(now);
    Logger::Out("[GemRoute-v2] tick=%llu thread=%lu stage=stone-use stone=%u caller=0x%llX",
        now, GetCurrentThreadId(), static_cast<unsigned>(ctx.Rdx), rw::Read<uint64_t>(ctx.Rsp));
}

void TraceTopSendHandler(CONTEXT& ctx)
{
    ctx.EFlags |= 0x10000;
    const auto id = static_cast<uint32_t>(ctx.Rcx);
    if (!PacketData::hasLogSwitch.load(std::memory_order_relaxed) || (id != 909 && id != 911 && id != 123)) return;
    const auto now = GetTickCount64();
    if (id == 909) g_lastTop909.store(now);
    if (id == 911) g_lastTop911.store(now);
    const auto topBase = Modules::GetInstance().GetModuleBase(0);
    const auto object = rw::Read<uintptr_t>(topBase + GameOffsets::TopKart::kNetworkInterface);
    const auto table = object ? rw::Read<uintptr_t>(object) : 0;
    const auto target = table ? rw::Read<uintptr_t>(table + 0x58) : 0;
    HMODULE targetModule = nullptr;
    if (target) GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
        GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCSTR>(target), &targetModule);
    char modulePath[MAX_PATH]{};
    if (targetModule) GetModuleFileNameA(targetModule, modulePath, MAX_PATH);
    const auto* name = std::strrchr(modulePath, '\\');
    Logger::Out("[GemRoute-v2] tick=%llu thread=%lu stage=top-send id=%u route=%u caller=0x%llX target=0x%llX module=%s targetRva=0x%llX",
        now, GetCurrentThreadId(), id, static_cast<unsigned>(ctx.R9 & 0xFF),
        rw::Read<uint64_t>(ctx.Rsp), static_cast<uint64_t>(target), name ? name + 1 : modulePath,
        static_cast<uint64_t>(targetModule ? target - reinterpret_cast<uintptr_t>(targetModule) : 0));
    if (id == 909) {
        const auto bytes = rw::ReadBytes(ctx.Rdx, 12);
        if (bytes.size() == 12) {
            uint32_t fields[3]{};
            std::memcpy(fields, bytes.data(), 12);
            Logger::Out("[GemRoute-v2] tick=%llu stage=top-909 field0=%u field4=%u stone=%u",
                now, fields[0], fields[1], fields[2]);
        }
    }
    if (id == 911) {
        // Constructor 0x1919260 writes uin, tick, two uint32 fields, one byte.
        // Keep the last three fields unnamed until their semantics are proven.
        const auto bytes = rw::ReadBytes(ctx.Rdx, 17);
        if (bytes.size() == 17) {
            uint32_t fields[4]{};
            std::memcpy(fields, bytes.data(), 16);
            Logger::Out("[GemRoute-v3] tick=%llu stage=top-911 uin=%u requestTick=%u field8=%u field12=%u field16=%u",
                now, fields[0], fields[1], fields[2], fields[3], bytes[16]);
        }
    }
}

void SendHandler(CONTEXT& ctx)
{
    uint16_t PacketId = static_cast<uint16_t>(ctx.Rdx);
    uintptr_t PacketAddr = ctx.R8;
    const bool logEnabled = PacketData::hasLogSwitch.load(std::memory_order_relaxed);
    if (logEnabled && (PacketId == 123 || PacketId == 909 || PacketId == 911)) {
        const auto networkBase = Modules::GetInstance().GetModuleBase(1);
        Logger::Out("[GemRoute-v3] tick=%llu thread=%lu stage=network-send id=%u hookRva=0x%llX",
            GetTickCount64(), GetCurrentThreadId(), PacketId, static_cast<uint64_t>(ctx.Rip - networkBase));
    }
#if _DEBUG
    Logger::Out("[SendMessage] PacketId=%d", PacketId);
#endif
    {
        switch (PacketId)
        {
            case PACK_TYPE::x82:
            {
                PacketData::Send::x82(PacketAddr);
                break;
            }
            case PACK_TYPE::x38F:
            {
                ctx.Rdx = 0;
                break;
            }
            case PACK_TYPE::x38D:
            {
                PacketData::Send::x38D(PacketAddr);
                break;
            }
            case PACK_TYPE::x6F:
            {
                PacketData::Send::x6F(PacketAddr);
                break;
            }
            case PACK_TYPE::x7A:
            {
                PacketData::Send::x7A(PacketAddr);
                break;
            }
            case PACK_TYPE::x7B:
            {
                PacketData::Send::x7B(PacketAddr);
                break;
            }
            case PACK_TYPE::x13C:
            {
                PacketData::Send::x13C(PacketAddr);
                break;
            }
            case PACK_TYPE::x13F:
            {
                PacketData::Send::x13F(PacketAddr);
                break;
            }
            default:
                break;
        }
    }
    if (logEnabled && (PacketId == 123 || PacketId == 909 || PacketId == 911)) {
        const auto tick = GetTickCount64();
        auto& last = PacketId == 123 ? g_lastReport123 : PacketId == 909 ? g_lastGem909 : g_lastGem911;
        last.store(tick, std::memory_order_relaxed);
        Logger::Out("[KickTrace-v1] seq=%llu tick=%llu thread=%lu direction=send-hook rawId=%u effectiveId=%u",
            ++g_kickTraceSequence, tick, GetCurrentThreadId(), PacketId,
            static_cast<unsigned>(ctx.Rdx));
    }
    ctx.Rax ^= ctx.Rsp;
    ctx.Rip += 3;
}

#if _DEBUG
static const std::unordered_map<uint16_t, int> logPacketConfig = {
  // { 100,320000 },
   //{ 551, 20000 },
   //{ 316, 0 },
   //{ 319, 0 },
   // { 437, 0 },
  //  { 529, 0 },
};

static bool ClaimOriginalCallDump(uint16_t packetId)
{
    static std::atomic_bool dumped437 = false;
    static std::atomic_bool dumped529 = false;
    std::atomic_bool* dumped = packetId == 437 ? &dumped437
        : packetId == 529 ? &dumped529 : nullptr;
    if (dumped == nullptr) return false;

    bool expected = false;
    return dumped->compare_exchange_strong(expected, true);
}
#endif

void RecvHandler(CONTEXT& ctx)
{
    // 主动调用收包入口会再次命中同一硬件断点；只放行，避免 RecvHandler 重入。
    if (ReceiveCall::IsSyntheticCall()) {
        ctx.EFlags |= 0x10000;
        return;
    }

    const ReceiveCall::ContextSnapshot receiveContext =
        ReceiveCall::CaptureContext(ctx);
    uintptr_t PacketAddr = receiveContext.packetData;
    uint16_t PacketId = static_cast<uint16_t>(ctx.R8);
    if (PacketAddr != 0 && PacketId == 0x6EBA) {
        PacketId = rw::Read<uint16_t>(PacketAddr + 0x8);
    }

    const uintptr_t networkBase = Modules::GetInstance().GetModuleBase(1);
    const bool logEnabled = PacketData::hasLogSwitch.load(std::memory_order_relaxed);
    // Record remote reason BEFORE the existing 460 interceptor hides its body.
    if (logEnabled) {
        TraceKickNotification(PacketId, PacketAddr, receiveContext.packetLength);
        if (PacketId == 910) {
            const auto bytes = rw::ReadBytes(PacketAddr,
                (std::min)(size_t{8}, static_cast<size_t>(receiveContext.packetLength)));
            if (bytes.size() == 8) {
                uint32_t fields[2]{};
                std::memcpy(fields, bytes.data(), 8);
                Logger::Out("[GemRoute-v2] tick=%llu thread=%lu stage=recv-910 field0=%u field4=%u",
                    GetTickCount64(), GetCurrentThreadId(), fields[0], fields[1]);
            }
        }
    }
    const bool intercepted = MessageInterceptor::InterceptReceivedMessage(
        PacketId, ctx, networkBase);
    if (intercepted) {
        Logger::Out("[RecvIntercept] PacketId=%u blocked, resume=0x%p",
            PacketId, reinterpret_cast<void*>(ctx.Rip));
        return;
    }

    if (PacketId == 100 && PacketAddr != 0)
    {
        const uint32_t qq = rw::Read<uint32_t>(PacketAddr + 35);
        PacketData::currentPlayerQQ.store(qq, std::memory_order_release);
        Logger::Out("[QQ获取调试 currentPlayerQQ=%u]", qq);
    }
#if _DEBUG
    // 需要记录日志的 PacketId 及其对应的默认长度，后续需要支持更多ID只需在这里添加即可
    auto it = logPacketConfig.find(PacketId);
    if (it != logPacketConfig.end() && PacketAddr != 0)
    {
        if (receiveContext.packetLength != 0 && ClaimOriginalCallDump(PacketId))
        {
            uint32_t dumpLength = receiveContext.packetLength;
            if (PacketId == 529 && receiveContext.packetLength >= 0x0F)
            {
                const uint16_t itemCount = rw::Read<uint16_t>(PacketAddr + 0x08);
                const uint32_t usedLength = 0x0A + static_cast<uint32_t>(itemCount) * 0x19 + 5;
                if (usedLength <= receiveContext.packetLength) dumpLength = usedLength;
            }
            // 使用收包调用提供的真实长度，确保 dump 可直接用于后续测试。
            LogRecvPrefixSnapshot(PacketId, "CallOriginal", PacketAddr, dumpLength);
            Logger::Out("[Call原包Dump] PacketId=%u packetAddr=0x%p packetLength=%u",
                PacketId, reinterpret_cast<void*>(PacketAddr),
                receiveContext.packetLength);
            Logger::Out("[CallDumpLength] PacketId=%u dumpLength=%u",
                PacketId, dumpLength);
        }
        LogRecvPrefixSnapshot(PacketId, "CallOriginal", PacketAddr, it->second);
    }
    Logger::Out("[RecvMessage] PacketId=%d", PacketId);
#endif

    {
        switch (PacketId)
        {
            case PACK_TYPE::x6F:
            {
                PacketData::Recv::x6F(PacketAddr);
                break;
            }
            case PACK_TYPE::x67:
            {
                PacketData::Recv::x67(PacketAddr);
                break;
            }
            case PACK_TYPE::x70:
            {
                PacketData::Recv::x70(PacketAddr);
                break;
            }
            case PACK_TYPE::x82:
            {
                PacketData::Recv::x82(PacketAddr);
                break;
            }
            case PACK_TYPE::x64:
            {
                PacketData::Recv::x64(PacketAddr);
                PacketData::QueueItemDatas529();
                break;
            }
            case PACK_TYPE::xE4:
            {
                PacketData::Recv::xE4(PacketAddr);
                break;
            }
            case PACK_TYPE::xA5:
            {
                PacketData::Recv::xA5(PacketAddr);
                break;
            }
            case PACK_TYPE::xA8:
            {
                PacketData::Recv::xA8(PacketAddr);
                break;
            }
            case PACK_TYPE::x10F:
            {
                PacketData::Recv::x10F(PacketAddr);
                break;
            }
            case PACK_TYPE::x1F4:
            {
                PacketData::Recv::x1F4(PacketAddr);
                break;
            }
            case PACK_TYPE::x1FD:
            {
                PacketData::Recv::x1FD(PacketAddr);
                break;
            }
            case PACK_TYPE::x211:
            {
                PacketData::Recv::x211(PacketAddr);
                break;
            }
            case PACK_TYPE::x227:
            {
                PacketData::Recv::x227(PacketAddr, receiveContext.packetLength);
                break;
            }
            case PACK_TYPE::x38B:
            {
                PacketData::Recv::x38B(PacketAddr, receiveContext.packetLength);
                break;
            }
            case PACK_TYPE::x3B4:
            {
                PacketData::Recv::x3B4(PacketAddr);
                break;
            }
            case PACK_TYPE::x4E8A:
            {
                PacketData::Recv::x4E8A(PacketAddr);
                break;
            }
            case PACK_TYPE::x358A:
            {
                PacketData::Recv::x358A(PacketAddr);
                break;
            }
            case PACK_TYPE::x320:
            {
                PacketData::Recv::x320(PacketAddr);
                break;
            }
            case PACK_TYPE::x6EFC:
            {
                PacketData::Recv::x6EFC(PacketAddr);
                break;
            }
            case PACK_TYPE::x13C:
            {
                PacketData::Recv::x13C(PacketAddr);
                break;
            }
            case PACK_TYPE::x13F:
            {
                PacketData::Recv::x13F(PacketAddr);
                break;
            }
            case PACK_TYPE::x1A5:
            {
                //PacketData::Recv::x1A5(PacketAddr); //仓库列表 这里的物品有皮肤槽 但是取不出来 太麻烦
                break;
            }
            case PACK_TYPE::x1B5:
            {
                //PacketData::Recv::x1A5(PacketAddr); //
                break;
            }
            case PACK_TYPE::x1A4:
            {
                //PacketData::Recv::x1A4(PacketAddr); //仓库状态
                break;
            }
            case PACK_TYPE::x235:
            {
                //PacketData::Recv::x235(PacketAddr);
                break;
            }
            default:
                break;
        }
    }
    ctx.EFlags |= 0x10000;
}
