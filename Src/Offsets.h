#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

#if defined(VMP_DEBUG)
#include "VMProtectSDK.h"
#define GHOST_VMP_BEGIN(name) VMProtectBeginUltra(name)
#define GHOST_VMP_END() VMProtectEnd()
#else
#define GHOST_VMP_BEGIN(name) ((void)0)
#define GHOST_VMP_END() ((void)0)
#endif

// Target build offsets/signatures are intentionally omitted.
// Placeholder table: fill in module-relative addresses and signatures for your build.
namespace GameOffsets
{
    inline constexpr uint32_t kGameBuild = 0;

    namespace Network
    {
        inline constexpr uintptr_t kSendHook = 0x0;
        // Multiplayer messages use an independently located sender.
        // Same arguments and cookie instruction as the normal sender, but a
        // separate function: the normal send hook does not observe this path.
        inline constexpr uintptr_t kPvpSendHook = 0x0;
        inline constexpr uintptr_t kReceiveHook = 0x0;
        inline constexpr uintptr_t kReceiveEntry = 0x0;
        // Seven-argument compatibility wrapper; never call its extended core directly.
        inline constexpr uintptr_t kBigEndianEntry = 0x0;
        inline constexpr uintptr_t kReceiveEpilogue = 0x0;

        inline constexpr uintptr_t kStackArg5 = 0x0;
        inline constexpr uintptr_t kStackArg6 = 0x0;
        inline constexpr uintptr_t kStackArg7 = 0x0;
        inline constexpr uintptr_t kStackArg8 = 0x0;

        inline constexpr std::array<uint8_t, 20> kSendHookSignature = {
            0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0
        };
        inline constexpr std::array<uint8_t, 20> kPvpSendHookSignature = {
            0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0
        };
        inline constexpr std::array<uint8_t, 10> kReceiveHookSignature = {
            0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0
        };
        inline constexpr std::array<uint8_t, 16> kReceiveEntrySignature = {
            0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0
        };
        inline constexpr std::array<uint8_t, 20> kBigEndianEntrySignature = {
            0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0
        };
        inline constexpr std::array<uint8_t, 20> kReceiveEpilogueSignature = {
            0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0
        };
    }

    namespace TopKart
    {
        // Diagnostic entry points verified against the 0 PE functions.
        inline constexpr uintptr_t kSendEntry = 0x0;
        inline constexpr uintptr_t kReportUseStone = 0x0;
        inline constexpr uintptr_t kNetworkInterface = 0x0;
        inline constexpr std::array<uint8_t, 11> kSendEntrySignature = {
            0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0
        };
        inline constexpr std::array<uint8_t, 10> kReportUseStoneSignature = {
            0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0
        };
        inline constexpr uintptr_t kLuaCall = 0x0;
        inline constexpr uintptr_t kLuaContext = 0x0;
        inline constexpr std::array<uint8_t, 15> kLuaCallSignature = {
            0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0
        };
    }

    inline bool SafeCompareBytes(uintptr_t address, const uint8_t* signature, size_t size) noexcept
    {
        if (address == 0 || signature == nullptr || size == 0) return false;
        __try {
            return std::memcmp(reinterpret_cast<const void*>(address), signature, size) == 0;
        } __except (1) {
            return false;
        }
    }

    template <size_t N>
    inline bool Matches(uintptr_t moduleBase, uintptr_t rva,
        const std::array<uint8_t, N>& signature) noexcept
    {
        return moduleBase != 0 &&
            SafeCompareBytes(moduleBase + rva, signature.data(), signature.size());
    }
}
