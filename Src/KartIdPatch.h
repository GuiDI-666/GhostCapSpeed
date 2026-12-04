#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace KartIdPatch
{
    // 卡丁车 ID 补丁表（由服务端 schema 生成）：
    // kCodecs[24] — m_uiKartID (field offset 0, uint32 varint)
    inline constexpr std::array<uint8_t, 256> kKartIdDecodeTable = {
        0x00, 0x02, 0x01, 0x03, 0x80, 0x82, 0x81, 0x83, 0x40, 0x42, 0x41, 0x43, 0xC0, 0xC2, 0xC1, 0xC3,
        0x20, 0x22, 0x21, 0x23, 0xA0, 0xA2, 0xA1, 0xA3, 0x60, 0x62, 0x61, 0x63, 0xE0, 0xE2, 0xE1, 0xE3,
        0x10, 0x12, 0x11, 0x13, 0x90, 0x92, 0x91, 0x93, 0x50, 0x52, 0x51, 0x53, 0xD0, 0xD2, 0xD1, 0xD3,
        0x30, 0x32, 0x31, 0x33, 0xB0, 0xB2, 0xB1, 0xB3, 0x70, 0x72, 0x71, 0x73, 0xF0, 0xF2, 0xF1, 0xF3,
        0x08, 0x0A, 0x09, 0x0B, 0x88, 0x8A, 0x89, 0x8B, 0x48, 0x4A, 0x49, 0x4B, 0xC8, 0xCA, 0xC9, 0xCB,
        0x28, 0x2A, 0x29, 0x2B, 0xA8, 0xAA, 0xA9, 0xAB, 0x68, 0x6A, 0x69, 0x6B, 0xE8, 0xEA, 0xE9, 0xEB,
        0x18, 0x1A, 0x19, 0x1B, 0x98, 0x9A, 0x99, 0x9B, 0x58, 0x5A, 0x59, 0x5B, 0xD8, 0xDA, 0xD9, 0xDB,
        0x38, 0x3A, 0x39, 0x3B, 0xB8, 0xBA, 0xB9, 0xBB, 0x78, 0x7A, 0x79, 0x7B, 0xF8, 0xFA, 0xF9, 0xFB,
        0x04, 0x06, 0x05, 0x07, 0x84, 0x86, 0x85, 0x87, 0x44, 0x46, 0x45, 0x47, 0xC4, 0xC6, 0xC5, 0xC7,
        0x24, 0x26, 0x25, 0x27, 0xA4, 0xA6, 0xA5, 0xA7, 0x64, 0x66, 0x65, 0x67, 0xE4, 0xE6, 0xE5, 0xE7,
        0x14, 0x16, 0x15, 0x17, 0x94, 0x96, 0x95, 0x97, 0x54, 0x56, 0x55, 0x57, 0xD4, 0xD6, 0xD5, 0xD7,
        0x34, 0x36, 0x35, 0x37, 0xB4, 0xB6, 0xB5, 0xB7, 0x74, 0x76, 0x75, 0x77, 0xF4, 0xF6, 0xF5, 0xF7,
        0x0C, 0x0E, 0x0D, 0x0F, 0x8C, 0x8E, 0x8D, 0x8F, 0x4C, 0x4E, 0x4D, 0x4F, 0xCC, 0xCE, 0xCD, 0xCF,
        0x2C, 0x2E, 0x2D, 0x2F, 0xAC, 0xAE, 0xAD, 0xAF, 0x6C, 0x6E, 0x6D, 0x6F, 0xEC, 0xEE, 0xED, 0xEF,
        0x1C, 0x1E, 0x1D, 0x1F, 0x9C, 0x9E, 0x9D, 0x9F, 0x5C, 0x5E, 0x5D, 0x5F, 0xDC, 0xDE, 0xDD, 0xDF,
        0x3C, 0x3E, 0x3D, 0x3F, 0xBC, 0xBE, 0xBD, 0xBF, 0x7C, 0x7E, 0x7D, 0x7F, 0xFC, 0xFE, 0xFD, 0xFF
    };

    // kCodecs[25] — 紧跟在 m_uiKartID 之后的 0x57 填充长度保护字节
    inline constexpr std::array<uint8_t, 256> kKartIdGuardDecodeTable = {
        0xEF, 0xE2, 0xE9, 0x01, 0xD9, 0xF5, 0x0D, 0x45, 0xC1, 0xC8, 0x76, 0xDE, 0x4F, 0xB7, 0x93, 0xF2,
        0xEE, 0xA3, 0xAF, 0x32, 0x0F, 0x89, 0x80, 0xC6, 0x3C, 0xB4, 0xE0, 0xF9, 0x54, 0x94, 0x48, 0x91,
        0x13, 0xCC, 0x8E, 0x88, 0xAD, 0xA4, 0xB5, 0xDA, 0xDF, 0x62, 0x0E, 0xD4, 0x00, 0x55, 0xBA, 0x1D,
        0xFD, 0xE1, 0xA6, 0xE5, 0x0B, 0x98, 0xC9, 0x17, 0x46, 0xF8, 0x19, 0xAC, 0x87, 0x4D, 0x23, 0x69,
        0x84, 0x0C, 0x36, 0xA0, 0xDB, 0xE8, 0xA7, 0x14, 0x49, 0xF4, 0x11, 0x37, 0x9F, 0x1C, 0xF7, 0x95,
        0x5C, 0xEA, 0x3D, 0x25, 0xA1, 0x44, 0x9B, 0x03, 0x53, 0xE4, 0x9A, 0x72, 0x2F, 0xA8, 0x7A, 0x43,
        0x7E, 0x34, 0x6A, 0x51, 0x07, 0x78, 0x6F, 0xE6, 0x90, 0x52, 0xD2, 0xD3, 0x2E, 0x68, 0xD8, 0xD0,
        0x41, 0x61, 0xB8, 0xB9, 0x4A, 0xAA, 0x5E, 0x6E, 0x21, 0x71, 0x82, 0xDC, 0x92, 0x7F, 0x8F, 0x29,
        0x08, 0xC4, 0xFF, 0x26, 0xC5, 0x6B, 0x8A, 0xAB, 0xED, 0xFE, 0x64, 0xD5, 0xA2, 0x18, 0x4C, 0x06,
        0x3A, 0xB0, 0xC3, 0x58, 0x38, 0x73, 0x3E, 0x2D, 0xE3, 0x28, 0xCE, 0x1E, 0x27, 0xEC, 0x6C, 0x42,
        0x9D, 0x30, 0x4E, 0x1A, 0x7D, 0xFA, 0x22, 0x09, 0xCA, 0xFC, 0x3F, 0x2B, 0xF3, 0x66, 0xF0, 0x33,
        0xBF, 0xBD, 0x12, 0xC2, 0xC0, 0x7C, 0xBB, 0xE7, 0x6D, 0x10, 0xBC, 0xEB, 0xBE, 0x1B, 0x9C, 0x50,
        0x16, 0xAE, 0x70, 0x31, 0xB1, 0xCD, 0xB2, 0xA5, 0xFB, 0x8D, 0xB6, 0xDD, 0x7B, 0x57, 0x81, 0x2A,
        0x0A, 0x8B, 0x67, 0x15, 0x60, 0x65, 0x1F, 0x39, 0xF6, 0x74, 0xB3, 0xA9, 0x85, 0xF1, 0x59, 0x20,
        0x5A, 0x96, 0x40, 0x63, 0x2C, 0x99, 0x5B, 0x47, 0xD7, 0x56, 0x8C, 0x77, 0x83, 0x02, 0x3B, 0xD6,
        0x4B, 0xCF, 0xD1, 0x75, 0x86, 0x5D, 0x24, 0x5F, 0xCB, 0x97, 0x35, 0x04, 0x05, 0xC7, 0x79, 0x9E
    };

    inline constexpr std::array<uint8_t, 256> BuildInverseTable(
        const std::array<uint8_t, 256>& decodeTable) noexcept
    {
        std::array<uint8_t, 256> table{};
        for (unsigned int i = 0; i < 256; ++i) {
            table[decodeTable[i]] = static_cast<uint8_t>(i);
        }
        return table;
    }

    inline constexpr auto kKartIdEncodeTable = BuildInverseTable(kKartIdDecodeTable);

    struct EncodedKartId
    {
        std::array<uint8_t, 5> bytes{};
        size_t length = 0;
    };

    struct KartIdField
    {
        size_t offset = 0;
        size_t length = 0;
        uint32_t value = 0;
    };

    inline EncodedKartId Encode(uint32_t value) noexcept
    {
        EncodedKartId encoded{};
        do {
            uint8_t decodedByte = static_cast<uint8_t>(value & 0x7Fu);
            value >>= 7u;
            if (value != 0) decodedByte |= 0x80u;
            encoded.bytes[encoded.length++] = kKartIdEncodeTable[decodedByte];
        } while (value != 0 && encoded.length < encoded.bytes.size());

        if (value != 0) {
            encoded.length = 0;
        }
        return encoded;
    }

    inline bool Decode(const uint8_t* encoded, size_t length, uint32_t& value) noexcept
    {
        if (encoded == nullptr || length == 0 || length > 5) return false;

        uint32_t decodedValue = 0;
        for (size_t i = 0; i < length; ++i) {
            const uint8_t decodedByte = kKartIdDecodeTable[encoded[i]];
            const bool isLast = (i + 1 == length);
            if ((!isLast && (decodedByte & 0x80u) == 0) ||
                (isLast && (decodedByte & 0x80u) != 0) ||
                (i == 4 && decodedByte > 0x0Fu)) {
                return false;
            }
            decodedValue |= static_cast<uint32_t>(decodedByte & 0x7Fu) << (i * 7u);
        }

        value = decodedValue;
        return true;
    }

    // 定位 551 保护流中的 m_uiKartID 字段：
    // 结构顺序为 [m_iMinTurnSpeed(0xD2 0xCB)] [m_iDefenseRate(0xFD)] [m_uiKartID varint] [guardByte] [0x57 * guard]
    // 兼容两种来源：
    // 1) 线上抓包模板（guard >= 1，后跟 guard 个 0x57 填充）
    // 2) mode==3 字段还原模板（guard == 0，即 0x2C，后跟 0 个 0x57 填充）
    inline bool FindField(const std::vector<uint8_t>& data,
        size_t searchStart,
        KartIdField& field,
        bool allowUnanchoredFallback = false) noexcept
    {
        const size_t n = data.size();

        // 优先使用左侧 0xD2 0xCB 0xFD 精确锚点 + 右侧 guardByte/0x57 校验
        for (size_t pos = searchStart; pos + 5 <= n; ++pos) {
            if (data[pos] != 0xD2u || data[pos + 1] != 0xCBu || data[pos + 2] != 0xFDu) {
                continue;
            }
            const size_t start = pos + 3;
            for (size_t len = 1; len <= 5 && start + len < n; ++len) {
                uint32_t decoded = 0;
                if (!Decode(data.data() + start, len, decoded) || decoded == 0) {
                    continue;
                }
                const size_t guardPos = start + len;
                const size_t padLen = kKartIdGuardDecodeTable[data[guardPos]];
                if (guardPos + 1 + padLen > n) {
                    continue;
                }
                bool padOk = true;
                for (size_t k = 0; k < padLen; ++k) {
                    if (data[guardPos + 1 + k] != 0x57u) {
                        padOk = false;
                        break;
                    }
                }
                if (!padOk) {
                    continue;
                }
                if (guardPos + 1 + padLen < n && data[guardPos + 1 + padLen] == 0x57u) {
                    continue;
                }
                field = { start, len, decoded };
                return true;
            }
        }

        // 回退路径（仅用于解析线上原始 551 包中可能出现非零 DefenseRate 的情况）
        if (allowUnanchoredFallback) {
            size_t i = searchStart;
            while (i < n) {
                if (data[i] != 0x57u) {
                    ++i;
                    continue;
                }
                const size_t padStart = i;
                while (i < n && data[i] == 0x57u) {
                    ++i;
                }
                const size_t runLen = i - padStart;
                if (padStart < 2 || runLen == 0 || runLen > 255) {
                    continue;
                }
                if (kKartIdGuardDecodeTable[data[padStart - 1]] != static_cast<uint8_t>(runLen)) {
                    continue;
                }
                const size_t kartEnd = padStart - 1;
                for (size_t len = 1; len <= 5 && len <= kartEnd; ++len) {
                    const size_t start = kartEnd - len;
                    uint32_t decoded = 0;
                    if (Decode(data.data() + start, len, decoded) &&
                        decoded >= 1000u && decoded <= 9999999u) {
                        field = { start, len, decoded };
                        return true;
                    }
                }
            }
        }
        return false;
    }

    inline bool PatchAll(std::vector<uint8_t>& target,
        uint32_t newKartId,
        size_t* patchedCount = nullptr)
    {
        if (patchedCount) *patchedCount = 0;
        if (newKartId == 0) return false;

        const EncodedKartId replacement = Encode(newKartId);
        if (replacement.length == 0) return false;

        std::vector<KartIdField> fields;
        size_t searchStart = 0;
        KartIdField field{};
        while (FindField(target, searchStart, field, false)) {
            fields.push_back(field);
            searchStart = field.offset + field.length + 2;
        }
        if (fields.empty()) return false;

        std::vector<uint8_t> rebuilt;
        rebuilt.reserve(target.size() + fields.size() * 2);
        size_t cursor = 0;
        for (const auto& f : fields) {
            rebuilt.insert(rebuilt.end(), target.begin() + cursor, target.begin() + f.offset);
            rebuilt.insert(rebuilt.end(),
                replacement.bytes.begin(),
                replacement.bytes.begin() + replacement.length);
            cursor = f.offset + f.length;
        }
        rebuilt.insert(rebuilt.end(), target.begin() + cursor, target.end());
        target.swap(rebuilt);

        if (patchedCount) *patchedCount = fields.size();
        return true;
    }

    // 从原始 551 包体中提取距离 ownerUserIdOffset 最近且在其之前的 m_uiKartID
    // （551 单条记录中 m_uiKartID 位于 m_uiUin 之前）
    inline uint32_t ExtractForOwner(const std::vector<uint8_t>& source,
        size_t ownerUserIdOffset) noexcept
    {
        uint32_t bestKartId = 0;
        size_t searchStart = 0;
        KartIdField field{};
        while (FindField(source, searchStart, field, true)) {
            if (ownerUserIdOffset == static_cast<size_t>(-1)) {
                return field.value;
            }
            if (field.offset < ownerUserIdOffset) {
                bestKartId = field.value;
            } else {
                break;
            }
            searchStart = field.offset + field.length + 2;
        }
        return bestKartId;
    }
}
