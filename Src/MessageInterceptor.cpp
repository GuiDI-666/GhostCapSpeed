#include "MessageInterceptor.h"

#include <array>
#include <algorithm>
#include <cstring>

namespace
{
    constexpr std::array<uint16_t, 1> kInterceptedPacketIds = {
        460
    };

}

bool MessageInterceptor::ShouldIntercept(uint16_t packetId)
{
    return std::find(kInterceptedPacketIds.begin(),
        kInterceptedPacketIds.end(), packetId) != kInterceptedPacketIds.end();
}

bool MessageInterceptor::InterceptReceivedMessage(uint16_t packetId,
    CONTEXT& ctx, uintptr_t networkBase)
{
    if (!ShouldIntercept(packetId) || networkBase == 0) return false;

    const uintptr_t epilogueAddress =
        networkBase + kReceiveEpilogueOffset;
    if (!GameOffsets::Matches(networkBase,
        GameOffsets::Network::kReceiveEpilogue,
        GameOffsets::Network::kReceiveEpilogueSignature)) {
        return false;
    }

    // The epilogue starts with "mov eax,r14d". Zero it so a blocked packet
    // reports an unhandled/false result to the caller.
    ctx.R14 = 0;
    ctx.Rip = epilogueAddress;
    ctx.EFlags |= 0x10000; // RF: do not immediately retrigger a debug trap.
    return true;
}
