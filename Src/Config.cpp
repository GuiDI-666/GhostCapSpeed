#include "Filer.h"
#include "PacketData.h"
#include "Cofig.h"



void LoadConfig() 
{
    auto& config = Config::GetInstance();

    // Release 默认配置：首次运行写入，不覆盖用户已有设置。
    // 仅补充不存在的键，绝不覆盖用户已经设置的内容。
    static const std::pair<const char*, const char*> releaseDefaults[] = {
        { "Speed227", "false" },
        { "GemSwitch", "0" },
        { "NickName", u8"大帅哥" },
        { "Items", "129099,127616,127618,135167,150525,150527,98830,136722,157778,150538,100474,100484,23379,148202,119059,119063,138126,115160,88865,132210,129287,98263,127438,127441,85942,63429,71452,94838,11376,136715,106674,109563,77236,126356,65864,109299,84869,126532,106676,135167,107370,75808,119062,115166,106675,130778,120646,122200,74362,144523,110709,120246,116735,26931,91957,124680,119067,163029,163030,163028,138124,138127,138125,135165,135168,135166,138413,144521,146556,146558,146559,146555,157776,146554,162917,163044,163043,163046,163047,85949,163048,163049" },
        { "CarData", "129099,127618,150525,98830,136722,157778,150538,119059,119063,138126,115160,88865,132210,129287,98263,127438,127441,85942,63429,71452,94838,11376,136715,106674,109563,77236,126356,65864,109299,84869,126532,106676,135167,107370,75808,119062,115166,106675,130778,120646,122200,74362,144523,110709,120246,116735,26931,91957,124680,119067,163029,163030,163028,138124,138127,138125,135165,135168,135166,138413,144521,146556,146558,146559,146555,157776,146554,162917,163044,163043,163046,163047,85949,163048,163049" },
        { "GemData", "21980,21986,21992" },
        { "Rememberkey", "true" },
    };
    for (const auto& entry : releaseDefaults) {
        if (!config.EnsureValue("Release", entry.first, entry.second)) {
            Logger::Out("[配置默认项写入失败 Release/%s]", entry.first);
        }
    }

    PacketData::hasLogSwitch = config.ReadBool("Debug", "LogSwitch", false);
    Logger::IsEnabled().store(
        PacketData::hasLogSwitch.load(std::memory_order_acquire),
        std::memory_order_release);
    PacketData::speed227 = config.ReadBool("Release", "Speed227", false);
    PacketData::gemSwitch = config.ReadBool("Release", "GemSwitch", false);

    const auto items = config.Read("Release", "Items");
    const auto cars = config.Read("Release", "CarData");
    const auto gems = config.Read("Release", "GemData");
    const std::string nickName = config.ReadSingleString("Release", "NickName");

    auto loadUniqueIds = [](const std::vector<std::string>& rawList, std::vector<uint32_t>& target) {
        target.clear();
        target.reserve(rawList.size());
        std::unordered_set<uint32_t> seen;
        seen.reserve(rawList.size());
        for (const auto& s : rawList) {
            try {
                const unsigned long parsed = std::stoul(s, nullptr, 0);
                if (parsed > 0 && parsed <= UINT32_MAX) {
                    const uint32_t id = static_cast<uint32_t>(parsed);
                    if (seen.insert(id).second) {
                        target.push_back(id);
                    }
                }
            }
            catch (...) {}
        }
    };

    std::lock_guard<std::mutex> profileLock(PacketData::profileDataMutex);
    loadUniqueIds(items, PacketData::itemDatas);
    loadUniqueIds(cars, PacketData::carDatas);
    loadUniqueIds(gems, PacketData::gemDatas);
    NickName = nickName;
}
