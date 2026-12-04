#pragma once

#include <cstdint>
#include <string>

namespace RuntimeSettings
{
    enum class AddResult
    {
        Added,
        AlreadyExists,
        PersistFailed
    };

    // These functions are the UI-to-DLL runtime command layer. Memory is
    // updated first; the INI write only preserves the value for next launch.
    bool SetNickName(const std::string& nickName);
    AddResult AddOtherItem(uint32_t itemId);
    AddResult AddCarItem(uint32_t itemId);
    bool SetSpeed227(bool enabled);
    bool SetGemSwitch(bool enabled);
}
