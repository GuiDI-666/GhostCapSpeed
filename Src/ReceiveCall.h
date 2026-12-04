#pragma once

#include "framework.h"
#include <cstdint>

namespace ReceiveCall
{
    struct ContextSnapshot
    {
        uintptr_t receiver = 0;
        uint32_t channel = 0;
        uint32_t routeFlags = 0;
        uintptr_t packetData = 0;
        uint32_t packetLength = 0;
        uintptr_t extraContext1 = 0;
        uintptr_t extraContext2 = 0;
    };

    // 在收包 Hook 现场保存游戏真实接收对象及透传参数。
    ContextSnapshot CaptureContext(const CONTEXT& ctx);

    // 至少收到过一次真实消息后才会返回 true。
    bool IsReady();

    // 主动调用收包入口期间返回 true，供硬件断点 Hook 避免递归处理。
    bool IsSyntheticCall();

    // 是否已从真实消息中捕获指定 PacketId 的完整调用上下文。
    bool HasCapturedContext(uint32_t packetId);
    uint32_t GetCapturedPacketLength(uint32_t packetId);

    // 使用同 PacketId 最近一次真实消息的 receiver/channel/附加参数调用。
    bool CallCaptured(uint32_t packetId, void* packetData,
        uint32_t packetLength, int64_t* returnValue = nullptr);

    // 使用最近一次真实收包的通道和附加上下文，主动送入一条消息。
    // packetData 必须在整个调用期间保持有效且可写。
    bool Call(uint32_t packetId, void* packetData, uint32_t packetLength,
        int64_t* returnValue = nullptr);

    // 将解密后的大端序明文先交给官方反序列化分发，再进入现有本地业务分发。
    bool CallBigEndian(uint32_t packetId, const void* packetData,
        uint16_t packetLength, int64_t* returnValue = nullptr);

    // 完整版本。通常优先使用上面的简化版本；只有明确知道协议通道时才覆盖参数。
    bool CallRaw(uint32_t channel, uint32_t packetId, uint32_t routeFlags,
        void* packetData, uint32_t packetLength,
        uintptr_t extraContext1, uintptr_t extraContext2,
        int64_t* returnValue = nullptr);
}
