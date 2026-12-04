#pragma once
#include <cstdint>
#include <unordered_map>

struct PayloadTemplate {
    const uint8_t* data;
    size_t size;
};

// Payload templates are intentionally omitted from the public repository.
// Replace these placeholders with your own data if you need the related features.
constexpr uint8_t payload_127616[] = { 0x00 };
constexpr uint8_t payload_157778[] = { 0x00 };
constexpr uint8_t payload_163043[] = { 0x00 };
