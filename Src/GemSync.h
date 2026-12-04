#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

// Network.dll 21910: 0x170E30 -> 0xBB7B0 -> 0x5D580.
// Decoded 907: count, 20 player slots (0x34 bytes each), trailing field.
namespace GemSync
{
    using Gems = std::array<uint32_t, 9>;
    inline constexpr size_t kPlayerStride = 0x34;
    inline constexpr size_t kEntryOffset = 0x0C;
    // Top-Kart 21910 consumes the SECOND entry field as the stone ID:
    // 0x1918C67..0x1918CA6 and 0x191FA63 (player + 0x10).
    inline constexpr size_t kGemOffset = kEntryOffset + 4;
    inline constexpr uint32_t kMaxPlayers = 20;
    inline constexpr uint32_t kMaxGems = 5;

    inline uint32_t Category(uint32_t id)
    {
        constexpr std::array<uint32_t, 8> starts = {
            21983, 21977, 21989, 22013, 22025, 22031, 22037, 22043
        };
        for (size_t i = 0; i < starts.size(); ++i)
            if (id >= starts[i] && id - starts[i] < 6) return static_cast<uint32_t>(i + 1);
        return 0;
    }

    inline uint32_t Read32(const uint8_t* data)
    {
        uint32_t value;
        std::memcpy(&value, data, sizeof(value));
        return value;
    }

    // Output is always cleared, including missing player / malformed packets.
    inline bool Parse(const uint8_t* data, size_t length, uint32_t playerQQ, Gems& output)
    {
        output = {};
        if (!data || length < 4 || playerQQ == 0) return false;
        const auto count = Read32(data);
        if (count > kMaxPlayers || count > (length - 4) / kPlayerStride) return false;
        Gems found{};
        bool matched = false;
        for (uint32_t i = 0; i < count; ++i) {
            const auto* player = data + 4 + i * kPlayerStride;
            const auto gems = Read32(player + 8);
            if (gems > kMaxGems) return false;
            if (Read32(player) != playerQQ) continue;
            if (matched) return false; // duplicate owner is ambiguous
            matched = true;
            for (uint32_t j = 0; j < gems; ++j) {
                const auto id = Read32(player + kGemOffset + j * 8);
                const auto category = Category(id);
                if (category != 0 && found[category] == 0) found[category] = id;
            }
        }
        output = found;
        return matched;
    }
}
