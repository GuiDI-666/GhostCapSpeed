#include "RuntimeSettings.h"

#include "Filer.h"
#include "PacketData.h"
#include "Cofig.h"

namespace
{
    std::string JoinValues(const std::vector<uint32_t>& values)
    {
        std::ostringstream stream;
        for (size_t i = 0; i < values.size(); ++i) {
            if (i != 0) stream << ',';
            stream << values[i];
        }
        return stream.str();
    }

    RuntimeSettings::AddResult AddValue(std::vector<uint32_t>& values,
        uint32_t value, const char* configKey)
    {
        std::string serialized;
        {
            std::lock_guard<std::mutex> lock(PacketData::profileDataMutex);
            if (std::find(values.begin(), values.end(), value) != values.end()) {
                return RuntimeSettings::AddResult::AlreadyExists;
            }
            values.push_back(value);
            serialized = JoinValues(values);
        }

        return Config::GetInstance().WriteString(
            "Release", configKey, serialized)
            ? RuntimeSettings::AddResult::Added
            : RuntimeSettings::AddResult::PersistFailed;
    }
}

bool RuntimeSettings::SetNickName(const std::string& nickName)
{
    {
        std::lock_guard<std::mutex> lock(PacketData::profileDataMutex);
        NickName = nickName;
    }
    return Config::GetInstance().WriteString(
        "Release", "NickName", nickName);
}

RuntimeSettings::AddResult RuntimeSettings::AddOtherItem(uint32_t itemId)
{
    return AddValue(PacketData::itemDatas, itemId, "Items");
}

RuntimeSettings::AddResult RuntimeSettings::AddCarItem(uint32_t itemId)
{
    return AddValue(PacketData::carDatas, itemId, "CarData");
}

bool RuntimeSettings::SetSpeed227(bool enabled)
{
    PacketData::speed227.store(enabled, std::memory_order_release);
    return Config::GetInstance().WriteBool("Release", "Speed227", enabled);
}

bool RuntimeSettings::SetGemSwitch(bool enabled)
{
    PacketData::gemSwitch.store(enabled, std::memory_order_release);
    return Config::GetInstance().WriteBool("Release", "GemSwitch", enabled);
}
