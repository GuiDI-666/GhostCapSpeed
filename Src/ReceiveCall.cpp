#include "ReceiveCall.h"

#include "Modules.hpp"
#include "Offsets.h"
#include <atomic>

namespace
{
    std::atomic<uintptr_t> g_receiver{};
    std::atomic<uint32_t> g_channel{};
    std::atomic<uint32_t> g_routeFlags{};
    std::atomic<uint32_t> g_lastPacketLength{};
    std::atomic<uintptr_t> g_extraContext1{};
    std::atomic<uintptr_t> g_extraContext2{};
    thread_local bool g_syntheticCall = false;
    thread_local DWORD g_lastSyntheticException = 0;
    std::mutex g_syntheticCallMutex;

    struct SavedContext
    {
        std::atomic<uintptr_t> receiver{};
        std::atomic<uint32_t> channel{};
        std::atomic<uint32_t> routeFlags{};
        std::atomic<uint32_t> packetLength{};
        std::atomic<uintptr_t> extraContext1{};
        std::atomic<uintptr_t> extraContext2{};

        void Store(const ReceiveCall::ContextSnapshot& value)
        {
            channel.store(value.channel, std::memory_order_relaxed);
            routeFlags.store(value.routeFlags, std::memory_order_relaxed);
            packetLength.store(value.packetLength, std::memory_order_relaxed);
            extraContext1.store(value.extraContext1, std::memory_order_relaxed);
            extraContext2.store(value.extraContext2, std::memory_order_relaxed);
            receiver.store(value.receiver, std::memory_order_release);
        }

        ReceiveCall::ContextSnapshot Load() const
        {
            ReceiveCall::ContextSnapshot value{};
            value.receiver = receiver.load(std::memory_order_acquire);
            value.channel = channel.load(std::memory_order_relaxed);
            value.routeFlags = routeFlags.load(std::memory_order_relaxed);
            value.packetLength = packetLength.load(std::memory_order_relaxed);
            value.extraContext1 = extraContext1.load(std::memory_order_relaxed);
            value.extraContext2 = extraContext2.load(std::memory_order_relaxed);
            return value;
        }
    };

    SavedContext g_context168;
    SavedContext g_context529;

    SavedContext* FindSavedContext(uint32_t packetId)
    {
        if (packetId == 168) return &g_context168;
        if (packetId == 529) return &g_context529;
        return nullptr;
    }

    using ReceiveEntry = int64_t(__fastcall*)(
        uintptr_t receiver,
        uint32_t channel,
        uint32_t packetId,
        uint32_t routeFlags,
        void* packetData,
        uint32_t packetLength,
        uintptr_t extraContext1,
        uintptr_t extraContext2);

    using BigEndianEntry = int32_t(__fastcall*)(
        int32_t packetId,
        const void* packetData,
        uint32_t packetLength,
        void* localPacketData,
        uint32_t* localPacketLength,
        void* scratchData,
        uint32_t flags);

    bool InvokeBigEndianEntrySafe(BigEndianEntry entry, uint32_t packetId,
        const void* packetData, uint16_t packetLength, void* localPacketData,
        uint32_t& localPacketLength, void* scratchData, int32_t& result)
    {
        __try {
            g_lastSyntheticException = 0;
            result = entry(static_cast<int32_t>(packetId), packetData,
                packetLength, localPacketData, &localPacketLength,
                scratchData, 0);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER) {
            g_lastSyntheticException = GetExceptionCode();
            result = 0;
            return false;
        }
    }

    bool InvokeReceiveEntrySafe(ReceiveEntry entry, uintptr_t receiver,
        uint32_t channel, uint32_t packetId, uint32_t routeFlags,
        void* packetData, uint32_t packetLength,
        uintptr_t extraContext1, uintptr_t extraContext2, int64_t& result)
    {
        __try {
            g_lastSyntheticException = 0;
            result = entry(receiver, channel, packetId, routeFlags, packetData,
                packetLength, extraContext1, extraContext2);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER) {
            g_lastSyntheticException = GetExceptionCode();
            result = 0;
            return false;
        }
    }

    bool CallWithReceiver(uintptr_t receiver, uint32_t channel,
        uint32_t packetId, uint32_t routeFlags, void* packetData,
        uint32_t packetLength, uintptr_t extraContext1,
        uintptr_t extraContext2, int64_t* returnValue)
    {
        const uintptr_t networkBase =
            Modules::GetInstance().GetModuleBase(1);
        if (receiver == 0 || networkBase == 0 || packetData == nullptr ||
            packetLength == 0) {
            return false;
        }

        GHOST_VMP_BEGIN("Ghost.ReceiveEntryResolve");
        const bool receiveEntryValid = GameOffsets::Matches(networkBase,
            GameOffsets::Network::kReceiveEntry,
            GameOffsets::Network::kReceiveEntrySignature);
        const auto receiveEntry = reinterpret_cast<ReceiveEntry>(
            networkBase + GameOffsets::Network::kReceiveEntry);
        GHOST_VMP_END();
        if (!receiveEntryValid) {
            Logger::Out("[%u] receive entry signature mismatch", GameOffsets::kGameBuild);
            return false;
        }
        std::lock_guard<std::mutex> lock(g_syntheticCallMutex);
        struct SyntheticCallGuard
        {
            bool previous = false;
            SyntheticCallGuard() : previous(g_syntheticCall) { g_syntheticCall = true; }
            ~SyntheticCallGuard() { g_syntheticCall = previous; }
        } guard;

        int64_t result = 0;
        if (!InvokeReceiveEntrySafe(receiveEntry, receiver, channel, packetId,
            routeFlags, packetData, packetLength, extraContext1,
            extraContext2, result)) {
            Logger::Out("[ReceiveCall失败] packetId=%u exception=0x%08X",
                packetId, static_cast<unsigned>(g_lastSyntheticException));
            if (returnValue != nullptr) *returnValue = 0;
            return false;
        }
        if (returnValue != nullptr) *returnValue = result;
        return true;
    }
}

ReceiveCall::ContextSnapshot ReceiveCall::CaptureContext(const CONTEXT& ctx)
{
    ContextSnapshot snapshot{};
    // sub_180413060 传入 receiver+0x10，故恢复真实 receiver。
    if (ctx.Rcx < 0x10 || ctx.Rsp == 0) return snapshot;

    snapshot.receiver = static_cast<uintptr_t>(ctx.Rcx - 0x10);
    snapshot.channel = static_cast<uint32_t>(ctx.Rdx);
    snapshot.routeFlags = static_cast<uint32_t>(ctx.R9);
    snapshot.packetData =
        *reinterpret_cast<const uintptr_t*>(ctx.Rsp +
            GameOffsets::Network::kStackArg5);
    snapshot.packetLength =
        *reinterpret_cast<const uint32_t*>(ctx.Rsp +
            GameOffsets::Network::kStackArg6);
    snapshot.extraContext1 =
        *reinterpret_cast<const uintptr_t*>(ctx.Rsp +
            GameOffsets::Network::kStackArg7);
    snapshot.extraContext2 =
        *reinterpret_cast<const uintptr_t*>(ctx.Rsp +
            GameOffsets::Network::kStackArg8);

    g_receiver.store(snapshot.receiver, std::memory_order_release);
    g_channel.store(snapshot.channel, std::memory_order_relaxed);
    g_routeFlags.store(snapshot.routeFlags, std::memory_order_relaxed);
    g_lastPacketLength.store(snapshot.packetLength, std::memory_order_relaxed);
    g_extraContext1.store(snapshot.extraContext1, std::memory_order_relaxed);
    g_extraContext2.store(snapshot.extraContext2, std::memory_order_relaxed);
    if (SavedContext* saved = FindSavedContext(static_cast<uint32_t>(ctx.R8))) {
        saved->Store(snapshot);
    }
    return snapshot;
}

bool ReceiveCall::IsReady()
{
    return g_receiver.load(std::memory_order_acquire) != 0;
}

bool ReceiveCall::IsSyntheticCall()
{
    return g_syntheticCall;
}

bool ReceiveCall::HasCapturedContext(uint32_t packetId)
{
    SavedContext* saved = FindSavedContext(packetId);
    return saved != nullptr &&
        saved->receiver.load(std::memory_order_acquire) != 0;
}

uint32_t ReceiveCall::GetCapturedPacketLength(uint32_t packetId)
{
    SavedContext* saved = FindSavedContext(packetId);
    return saved == nullptr
        ? 0
        : saved->packetLength.load(std::memory_order_relaxed);
}

bool ReceiveCall::CallCaptured(uint32_t packetId, void* packetData,
    uint32_t packetLength, int64_t* returnValue)
{
    SavedContext* saved = FindSavedContext(packetId);
    if (saved == nullptr) return false;
    const ContextSnapshot context = saved->Load();
    return CallWithReceiver(context.receiver, context.channel, packetId,
        context.routeFlags, packetData, packetLength, context.extraContext1,
        context.extraContext2, returnValue);
}

bool ReceiveCall::Call(uint32_t packetId, void* packetData,
    uint32_t packetLength, int64_t* returnValue)
{
    return CallRaw(
        g_channel.load(std::memory_order_relaxed),
        packetId,
        g_routeFlags.load(std::memory_order_relaxed),
        packetData,
        packetLength,
        g_extraContext1.load(std::memory_order_relaxed),
        g_extraContext2.load(std::memory_order_relaxed),
        returnValue);
}

bool ReceiveCall::CallBigEndian(uint32_t packetId, const void* packetData,
    uint16_t packetLength, int64_t* returnValue)
{
    const uintptr_t networkBase =
        Modules::GetInstance().GetModuleBase(1);
    if (networkBase == 0 || packetData == nullptr || packetLength == 0) {
        return false;
    }

    uint32_t localCapacity = 0;
    if (packetId == 529) localCapacity = 0x1F37F;
    else if (packetId == 437) localCapacity = 0x2D34B;
    else return false;

    std::vector<uint8_t> localPacket(localCapacity, 0);
    std::array<uint8_t, 0x104> scratchData{};
    uint32_t localPacketLength = 0;
    int32_t parseResult = 0;
    GHOST_VMP_BEGIN("Ghost.BigEndianEntryResolve");
    const bool bigEndianEntryValid = GameOffsets::Matches(networkBase,
        GameOffsets::Network::kBigEndianEntry,
        GameOffsets::Network::kBigEndianEntrySignature);
    const auto bigEndianEntry = reinterpret_cast<BigEndianEntry>(
        networkBase + GameOffsets::Network::kBigEndianEntry);
    GHOST_VMP_END();
    if (!bigEndianEntryValid) {
        Logger::Out("[%u] big-endian entry signature mismatch", GameOffsets::kGameBuild);
        return false;
    }
    if (!InvokeBigEndianEntrySafe(bigEndianEntry, packetId, packetData,
        packetLength, localPacket.data(), localPacketLength,
        scratchData.data(), parseResult)) {
        Logger::Out("[BigEndianCall失败] packetId=%u exception=0x%08X",
            packetId, static_cast<unsigned>(g_lastSyntheticException));
        return false;
    }
    if (parseResult == 0 || localPacketLength == 0 ||
        localPacketLength > localCapacity) {
        Logger::Out("[BigEndianCall解析失败] packetId=%u result=%d localLength=%u",
            packetId, parseResult, localPacketLength);
        return false;
    }

    Logger::Out("[BigEndianCall解析成功] packetId=%u bigEndianLength=%u localStructSize=%u",
        packetId, packetLength, localPacketLength);

    return Call(packetId, localPacket.data(), localPacketLength,
        returnValue);
}

bool ReceiveCall::CallRaw(uint32_t channel, uint32_t packetId,
    uint32_t routeFlags, void* packetData, uint32_t packetLength,
    uintptr_t extraContext1, uintptr_t extraContext2, int64_t* returnValue)
{
    return CallWithReceiver(g_receiver.load(std::memory_order_acquire), channel,
        packetId, routeFlags, packetData, packetLength, extraContext1,
        extraContext2, returnValue);
}
