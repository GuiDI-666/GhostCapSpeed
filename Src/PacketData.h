#ifndef __PACKETDATA_H__
#define __PACKETDATA_H__

#include "framework.h"

namespace PacketData
{
    extern std::atomic_bool hasLogSwitch;
    extern std::atomic_bool speed227;
    extern std::atomic_bool gemSwitch;
    extern std::atomic<uint32_t> currentPlayerQQ;
    extern std::atomic<uint32_t> newItem;
    extern std::atomic<uint32_t> OldItem;

    extern std::vector<uint32_t> itemDatas;
    extern std::vector<uint32_t> carDatas;
    extern std::vector<uint32_t> gemDatas;
    extern const std::array<std::array<uint32_t, 8>, 9> skinDatas;
    extern std::mutex profileDataMutex;

    void QueueItemDatas529();
    void StopItemDatas529();
    // 其它道具ID + 赛车道具ID，按原顺序合并去重后的背包道具ID集合。
    std::vector<uint32_t> GetBackpackItemIdsSnapshot();

    struct ItemCallResult
    {
        bool ready = false;
        bool called168 = false;
        bool called529 = false;
    };

    ItemCallResult CallItem168And529(uint32_t itemId,
        uint32_t quantity = 1);

    namespace Send {
        void x82(uintptr_t& packetAddr);
        void x38D(uintptr_t& packetAddr);
        void x6F(uintptr_t& packetAddr);
        void x7A(uintptr_t& packetAddr);
        void x7B(uintptr_t& packetAddr);
        void xA5(uintptr_t& packetAddr);
        void x13C(uintptr_t& packetAddr);
        void x13F(uintptr_t& packetAddr);

    }

    namespace Recv {
        void x6F(uintptr_t& packetAddr);
        void x82(uintptr_t& packetAddr);
        void x67(uintptr_t& packetAddr);
        void x70(uintptr_t& packetAddr);
        void x64(uintptr_t& packetAddr);
        void xE4(uintptr_t& packetAddr);
        void xA5(uintptr_t& packetAddr);
        void xA8(uintptr_t& packetAddr);
        void x10F(uintptr_t& packetAddr);
        void x1F4(uintptr_t& packetAddr);
        void x1FD(uintptr_t& packetAddr);
        void x211(uintptr_t& packetAddr);
        void x227(uintptr_t& packetAddr, uint32_t packetLength = 0);
        void x38B(uintptr_t& packetAddr, uint32_t packetLength);
        void x3B4(uintptr_t& packetAddr);
        void x4E8A(uintptr_t& packetAddr);
        void x6EFC(uintptr_t& packetAddr);
        void x358A(uintptr_t& packetAddr);
        void x320(uintptr_t& packetAddr);
        void x13C(uintptr_t& packetAddr);
        void x13F(uintptr_t& packetAddr);
        void x1A5(uintptr_t& packetAddr);
        void x1B5(uintptr_t& packetAddr);
        void x1A4(uintptr_t& packetAddr);
        void x235(uintptr_t& packetAddr);
    }

    struct GemResult
    {
        uint32_t rebirthGem = 0; // 1 重生
        uint32_t efficiencyGem = 0; // 2 效率
        uint32_t toughnessGem = 0; // 3 坚韧
        uint32_t afterEffectGem = 0; // 4 后发
        uint32_t revengeGem = 0; // 5 复仇
        uint32_t lightningGem = 0; // 6 闪电
        uint32_t attackGem = 0; // 7 攻击
        uint32_t copyGem = 0; // 8 复制
    };

    template <std::size_t N>
    constexpr auto BytesToHexString(const std::array<uint8_t, N>& data) noexcept
    {
        if constexpr (N == 0) {
            return std::array<char, 0>{};
        }

        constexpr std::size_t str_len = (N * 3) - 1;
        std::array<char, str_len> result{};

        constexpr char hex_chars[] = "0123456789ABCDEF";

        char* buffer = result.data();

        for (std::size_t i = 0; i < N; ++i)
        {
            const uint8_t byte = data[i];

            *buffer++ = hex_chars[(byte >> 4) & 0x0F];
            *buffer++ = hex_chars[byte & 0x0F];

            if (i + 1 < N) {
                *buffer++ = ' ';
            }
        }

        return result;
    }
}

#endif
