#pragma once

#include <Windows.h>
#include <cstdint>
#include "Offsets.h"

namespace MessageInterceptor
{
    // Network.dll 21910: receive function epilogue. Jumping here bypasses the
    // saved-ID/object dispatch and lets the original function restore its own
    // nonvolatile registers and stack before returning.
    inline constexpr uintptr_t kReceiveEpilogueOffset =
        GameOffsets::Network::kReceiveEpilogue;

    bool ShouldIntercept(uint16_t packetId);

    // Returns true only when the target ID and the expected epilogue
    // signature both match. On success ctx resumes at the original epilogue.
    bool InterceptReceivedMessage(uint16_t packetId,
        CONTEXT& ctx, uintptr_t networkBase);
}
