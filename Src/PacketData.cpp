#include "Struct.h"
#include "PacketData.h"
#include "GemSync.h"
#include "Filer.h"
#include "payload_227.h"
#include <intrin.h>
#if defined(VMP_DEBUG)
#include "VMProtectSDK.h"
#endif
#include "LuaExecutor.h"
#include "ReceiveCall.h"
#include "KartIdPatch.h"
#include <cstdint>
#include <vector>
#include <string>
#include <cstring>
#include <condition_variable>
#include <deque>

namespace
{
    std::atomic<uint32_t> ShapeSuitID{ 0 };
    std::atomic<uint32_t> KartItemID{ 0 };
    std::atomic<bool> ChuFa316{ false };
    std::atomic<uint32_t> DstUin{ 0 };

    std::mutex g_loginIdMutex;
    struct CachedLoginId
    {
        std::array<uint8_t, 4> bytes{};
        uint32_t ownerQQ = 0;
        bool valid = false;
    } g_cachedLoginId;
}

std::string NickName;
std::atomic<uint32_t> PacketData::currentPlayerQQ{ 0 };
std::atomic<uint32_t> PacketData::newItem{ 0 };
std::atomic<uint32_t> PacketData::OldItem{ 0 };
std::atomic_bool PacketData::hasLogSwitch{ false };
std::atomic_bool PacketData::speed227{ false };
std::atomic_bool PacketData::gemSwitch{ false };
std::mutex PacketData::profileDataMutex;

namespace
{
    std::atomic<uint32_t> g_pendingItem111{};
    std::atomic<uint32_t> g_pendingQuantity111{ 1 };

    struct ItemDatas529Job
    {
        uint32_t uin = 0;
        std::vector<uint32_t> backpackItemIds;
    };

    std::mutex g_itemDatas529Mutex;
    std::condition_variable g_itemDatas529Condition;
    std::deque<ItemDatas529Job> g_itemDatas529Jobs;
    std::thread g_itemDatas529Thread;
    bool g_stopItemDatas529 = false;

    void WriteUint32LE(std::vector<uint8_t>& packet, size_t offset, uint32_t value)
    {
        if (offset + sizeof(value) > packet.size()) return;
        packet[offset] = static_cast<uint8_t>(value);
        packet[offset + 1] = static_cast<uint8_t>(value >> 8);
        packet[offset + 2] = static_cast<uint8_t>(value >> 16);
        packet[offset + 3] = static_cast<uint8_t>(value >> 24);
    }

    void WriteUint16BE(std::vector<uint8_t>& packet, size_t offset, uint16_t value)
    {
        if (offset + sizeof(value) > packet.size()) return;
        packet[offset] = static_cast<uint8_t>(value >> 8);
        packet[offset + 1] = static_cast<uint8_t>(value);
    }

    void WriteUint32BE(std::vector<uint8_t>& packet, size_t offset, uint32_t value)
    {
        if (offset + sizeof(value) > packet.size()) return;
        packet[offset] = static_cast<uint8_t>(value >> 24);
        packet[offset + 1] = static_cast<uint8_t>(value >> 16);
        packet[offset + 2] = static_cast<uint8_t>(value >> 8);
        packet[offset + 3] = static_cast<uint8_t>(value);
    }

    uint32_t CurrentUnixTime()
    {
        return static_cast<uint32_t>(
            std::chrono::system_clock::to_time_t(
                std::chrono::system_clock::now()));
    }

    std::vector<uint8_t> MakePacket168(uint32_t uin, uint32_t itemId, uint32_t quantity)
    {
        // Dump 格式：0x47 字节头部 + uint16 条目数 + 25 字节条目。
        // 游戏传入的是固定容量缓冲区；有效内容由条目数决定。
        std::vector<uint8_t> packet(5063, 0);
        WriteUint32LE(packet, 2, uin);
        const uint8_t headerTail[] = { 0x0F, 0x8A, 0x01 };
        std::copy(std::begin(headerTail), std::end(headerTail), packet.begin() + 6);
        packet[0x47] = 1;

        constexpr size_t recordOffset = 0x49;
        WriteUint32LE(packet, recordOffset, itemId);
        WriteUint32LE(packet, recordOffset + 4, quantity);
        WriteUint32LE(packet, recordOffset + 8, 168);
        WriteUint32LE(packet, recordOffset + 13, CurrentUnixTime());
        return packet;
    }

    std::vector<uint8_t> MakePacket529(uint32_t uin,
        const std::vector<uint32_t>& items, uint32_t quantity)
    {
        // sub_18021DD60 输入：总结构和每个 ItemInfo 均带大端序长度字段。
        constexpr size_t recordBaseOffset = 0x0C;
        constexpr size_t recordSize = 0x19;
        constexpr size_t tailSize = 5;
        const uint16_t itemCount = static_cast<uint16_t>(
            (std::min)(items.size(), static_cast<size_t>(0xC8)));
        const size_t packetLength = recordBaseOffset +
            static_cast<size_t>(itemCount) * recordSize + tailSize;
        std::vector<uint8_t> packet(packetLength, 0);

        WriteUint16BE(packet, 0, static_cast<uint16_t>(packetLength)); // len
        WriteUint32BE(packet, 2, uin); // Uin
        WriteUint32BE(packet, 6, uin); // SrcUin
        WriteUint16BE(packet, 10, itemCount); // ItemNum

        const uint32_t currentTime = CurrentUnixTime();
        for (uint16_t i = 0; i < itemCount; i++)
        {
            const size_t recordOffset = recordBaseOffset + static_cast<size_t>(i) * recordSize;
            WriteUint16BE(packet, recordOffset, static_cast<uint16_t>(recordSize)); // len
            WriteUint32BE(packet, recordOffset + 2, items[i]);         // ItemID
            WriteUint32BE(packet, recordOffset + 6, quantity);         // ItemNum
            WriteUint32BE(packet, recordOffset + 10, UINT32_MAX);      // AvailPeriod
            packet[recordOffset + 14] = 0;                             // Status
            WriteUint32BE(packet, recordOffset + 15, currentTime);     // ObtainTime
            WriteUint32BE(packet, recordOffset + 19, 0);               // OtherAttribute
            WriteUint16BE(packet, recordOffset + 23, 0);               // ItemType
        }

        const size_t tailOffset = recordBaseOffset + static_cast<size_t>(itemCount) * recordSize;
        WriteUint16BE(packet, tailOffset, 0);     // AttachLen
        WriteUint16BE(packet, tailOffset + 2, 0); // AddKartNum
        packet[tailOffset + 4] = 0;               // IncRedPacketNum
        return packet;
    }

    std::vector<uint8_t> MakePacket529(uint32_t uin, uint32_t itemId, uint32_t quantity)
    {
        return MakePacket529(uin, std::vector<uint32_t>{ itemId }, quantity);
    }

    void ItemDatas529ThreadProc()
    {
        for (;;)
        {
            ItemDatas529Job job;
            {
                std::unique_lock<std::mutex> lock(g_itemDatas529Mutex);
                g_itemDatas529Condition.wait(lock, []() {
                    return g_stopItemDatas529 || !g_itemDatas529Jobs.empty();
                });
                if (g_stopItemDatas529 && g_itemDatas529Jobs.empty()) return;
                job = std::move(g_itemDatas529Jobs.front());
                g_itemDatas529Jobs.pop_front();
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            if (!ReceiveCall::IsReady() || job.uin == 0 ||
                job.backpackItemIds.empty())
            {
                Logger::Out("[529背包道具] 调用条件未就绪 uin=%u backpackItemCount=%zu",
                    job.uin, job.backpackItemIds.size());
                continue;
            }

            std::vector<uint8_t> packet = MakePacket529(
                job.uin, job.backpackItemIds, 1);
            const bool called = ReceiveCall::CallBigEndian(
                529, packet.data(), static_cast<uint16_t>(packet.size()));
            const size_t bodyLength = packet.size();
            Logger::Out("[529背包道具] uin=%u backpackItemCount=%zu bodyLength=%zu call529=%d",
                job.uin, job.backpackItemIds.size(), bodyLength,
                called ? 1 : 0);
        }
    }
}

static std::string bytes_to_hex_string(const uint8_t* data, size_t size)
{
    static constexpr char hex[] = "0123456789ABCDEF";
    std::string result;
    result.reserve(size * 3);
    for (size_t i = 0; i < size; ++i) {
        if (i > 0) result.push_back(' ');
        result.push_back(hex[(data[i] >> 4) & 0x0F]);
        result.push_back(hex[data[i] & 0x0F]);
    }
    return result;
}

static constexpr std::array<uint32_t, 36> kSpeedSuperN2O = {
    138124,138125,138126,138127,135165,135166,135167,135168,127616,163037,144521,138413,163039,146556,163040,146558,163041,146559,163042,
    150527,163030,146555,157776,153754,163043,163044,168552,171070,131937,171055,171076,171073,171078,127617,171074,177929
};
static constexpr std::array<uint32_t, 4> kSpeedThere = {
    157778,162917,163028,171075
};

template <size_t N>
static bool ContainsItemId(const std::array<uint32_t, N>& list, uint32_t id) noexcept
{
    for (uint32_t entry : list) {
        if (entry == id) return true;
    }
    return false;
}

std::vector<uint32_t> PacketData::itemDatas = {
    129099/*至尊·火麒麟*/, 127616/*至尊-玉麒麟*/,
    127618/*至尊·影龙*/, 135167/*至尊-烛龙*/,
    150525/*至尊·玄冥*/, 150527/*至尊-真武*/,
    157778, 163028,162917
};

std::vector<uint32_t> PacketData::carDatas = {
    129099/*至尊·火麒麟*/,
    127618/*至尊·影龙*/,
    150525/*至尊·玄冥*/,
};

std::vector<uint32_t> PacketData::gemDatas = {
    21980/*效率宝珠LV4*/,
    21986/*重生宝珠LV4*/
};

// {车辆代码, 皮肤代码, 皮肤阶级值, 皮肤阶级代码, 外改龙头, 外改尾翼, 外改侧翼, 外改轮胎}
const std::array<std::array<uint32_t, 8>, 9> PacketData::skinDatas = {{
    { 129099, 127616, 0, 127616, 0, 0, 0, 0 },
    { 127618, 0, 0, 0, 0, 0, 0, 0 },
    { 150525, 0, 0, 0, 0, 0, 0, 0 },
    { 157778, 0, 0, 0, 0, 0, 0, 0 },
    { 163043, 0, 0, 0, 0, 0, 0, 0 },
    { 106675, 0, 0, 0, 0, 0, 0, 0 },
    { 88865, 0, 0, 0, 0, 0, 0, 0 },
    { 85949, 0, 0, 0, 0, 0, 0, 0 },
    { 75808, 0, 0, 0, 0, 0, 0, 0 },
}};

void PacketData::QueueItemDatas529()
{
    ItemDatas529Job job;
    job.uin = currentPlayerQQ.load(std::memory_order_acquire);
    job.backpackItemIds = GetBackpackItemIdsSnapshot();

    {
        std::lock_guard<std::mutex> lock(g_itemDatas529Mutex);
        if (!g_itemDatas529Thread.joinable())
        {
            g_stopItemDatas529 = false;
            g_itemDatas529Thread = std::thread(ItemDatas529ThreadProc);
        }
        g_itemDatas529Jobs.push_back(std::move(job));
    }
    g_itemDatas529Condition.notify_one();
}

std::vector<uint32_t> PacketData::GetBackpackItemIdsSnapshot()
{
    std::vector<uint32_t> backpackItemIds;
    std::unordered_set<uint32_t> seen;
    std::lock_guard<std::mutex> lock(profileDataMutex);

    backpackItemIds.reserve(itemDatas.size() + carDatas.size());
    const auto appendUnique = [&](const std::vector<uint32_t>& source) {
        for (const uint32_t itemId : source) {
            if (itemId != 0 && seen.insert(itemId).second) {
                backpackItemIds.push_back(itemId);
            }
        }
    };
    appendUnique(itemDatas);
    appendUnique(carDatas);
    return backpackItemIds;
}

PacketData::ItemCallResult PacketData::CallItem168And529(
    uint32_t itemId, uint32_t quantity)
{
    ItemCallResult result{};
    const uint32_t uin = currentPlayerQQ.load(std::memory_order_acquire);
    if (itemId == 0 || quantity == 0 || !ReceiveCall::IsReady() || uin == 0) {
        Logger::Out("[UI添加道具] 调用条件未就绪 itemID=%u quantity=%u",
            itemId, quantity);
        return result;
    }

    result.ready = true;
    std::vector<uint8_t> packet168 = MakePacket168(uin, itemId, quantity);
    std::vector<uint8_t> packet529 = MakePacket529(uin, itemId, quantity);
    result.called168 = ReceiveCall::Call(
        168, packet168.data(), static_cast<uint32_t>(packet168.size()));
    result.called529 = ReceiveCall::CallBigEndian(
        529, packet529.data(), static_cast<uint16_t>(packet529.size()));
    Logger::Out("[UI添加道具] itemID=%u quantity=%u call168=%d call529=%d",
        itemId, quantity, result.called168 ? 1 : 0,
        result.called529 ? 1 : 0);
    return result;
}

void PacketData::StopItemDatas529()
{
    {
        std::lock_guard<std::mutex> lock(g_itemDatas529Mutex);
        g_stopItemDatas529 = true;
        g_itemDatas529Jobs.clear();
    }
    g_itemDatas529Condition.notify_all();
    if (g_itemDatas529Thread.joinable())
    {
        g_itemDatas529Thread.join();
    }
}

namespace {
    std::mutex g_gemSyncMutex;
    GemSync::Gems g_serverGems{};
    uint32_t g_gemOwner = 0;
}

void PacketData::Send::x82(uintptr_t& packetAddr)
{
    if (packetAddr == 0) return;
    const uint32_t currentNew = rw::Read<uint32_t>(packetAddr + 0xA);
    const uint32_t currentOld = rw::Read<uint32_t>(packetAddr + 0xF);
    newItem.store(currentNew, std::memory_order_release);
    OldItem.store(currentOld, std::memory_order_release);

    if (ChuFa316.exchange(false, std::memory_order_acq_rel))
    {
        if (currentNew != KartItemID.load(std::memory_order_acquire))
        {
            ShapeSuitID.store(0, std::memory_order_release);
        }
    }
    else
    {
        ShapeSuitID.store(0, std::memory_order_release);
    }
}

void PacketData::Send::x38D(uintptr_t& packetAddr)
{
    if (!PacketData::gemSwitch.load(std::memory_order_relaxed) || packetAddr == 0) return;
    const uint32_t gem = rw::Read<uint32_t>(packetAddr + 0x8);
    const uint32_t category = GemSync::Category(gem);
    if (category == 0) return;
    const uint32_t owner = currentPlayerQQ.load(std::memory_order_acquire);
    uint32_t serverGem = 0;
    {
        std::lock_guard<std::mutex> lock(g_gemSyncMutex);
        if (g_gemOwner == owner && g_gemOwner != 0)
            serverGem = g_serverGems[category];
    }
    if (serverGem != 0) {
        rw::Write(packetAddr + 0x8, serverGem);
    }
    if (PacketData::hasLogSwitch.load(std::memory_order_relaxed)) {
        Logger::Out("[GemSync909] local=%u category=%u server=%u action=%s",
            gem, category, serverGem, serverGem ? "mapped" : "unchanged-no-server-gem");
    }
}

void PacketData::Send::x6F(uintptr_t& packetAddr) //111
{
    if (packetAddr == 0) return;
    const uint16_t contentlen = rw::Read<uint16_t>(packetAddr + 0xE);
    if (contentlen == 0 || contentlen > 1024) {
        return;
    }

    std::vector<uint8_t> content = rw::ReadBytes(packetAddr + 0x10, contentlen);
    if (content.empty()) {
        return;
    }

    std::string contentText(content.begin(), content.end());
    while (!contentText.empty() && contentText.back() == '\0') {
        contentText.pop_back();
    }

    // 支持“itemID”或“itemID 数量”，也接受逗号、*、x 作为分隔符。
    std::replace_if(contentText.begin(), contentText.end(), [](char ch) {
        return ch == ',' || ch == '*' || ch == 'x' || ch == 'X' || ch == ':';
    }, ' ');

    std::istringstream input(contentText);
    uint64_t itemId = 0;
    uint64_t quantity = 1;
    if (!(input >> itemId)) return;
    if (!(input >> quantity)) {
        input.clear();
        quantity = 1;
    }

    std::string trailingText;
    if ((input >> trailingText) || itemId == 0 || quantity == 0 ||
        itemId > UINT32_MAX || quantity > UINT32_MAX) {
        return;
    }

    // 先发布数量，再发布 itemID；收包 111 使用 exchange 保证只消费一次。
    g_pendingQuantity111.store(static_cast<uint32_t>(quantity),
        std::memory_order_relaxed);
    g_pendingItem111.store(static_cast<uint32_t>(itemId),
        std::memory_order_release);
    Logger::Out("[111发包] itemID=%u quantity=%u",
        static_cast<uint32_t>(itemId), static_cast<uint32_t>(quantity));
}

void PacketData::Send::x7A(uintptr_t& packetAddr)//122
{
    if (packetAddr == 0) return;
    DstUin.store(rw::Read<uint32_t>(packetAddr + 0x19), std::memory_order_release);
}

void PacketData::Send::x7B(uintptr_t& packetAddr) //123
{
    (void)packetAddr;
}

void PacketData::Send::xA5(uintptr_t& packetAddr) //165
{
    if (packetAddr == 0) return;
    rw::Write<uint8_t>(packetAddr + 0x8, 1);
}

void PacketData::Send::x13C(uintptr_t& packetAddr) //316
{
    if (packetAddr == 0) return;
    const uint32_t kartId = rw::Read<uint32_t>(packetAddr + 0x8);
    const uint32_t suitId = rw::Read<uint32_t>(packetAddr + 0x1D);
    KartItemID.store(kartId, std::memory_order_release);
    ShapeSuitID.store(suitId, std::memory_order_release);

    if (kartId != newItem.load(std::memory_order_acquire))
    {
        ChuFa316.store(true, std::memory_order_release);
    }

    Logger::Out("[316调试] KartItemID=%u ShapeSuitID=%u", kartId, suitId);
}

void PacketData::Send::x13F(uintptr_t& packetAddr) //319
{
    (void)packetAddr;
}

// ==============================================
void PacketData::Recv::x6F(uintptr_t& packetAddr)
{
    (void)packetAddr;

    const uint32_t itemId = g_pendingItem111.exchange(
        0, std::memory_order_acq_rel);
    if (itemId == 0) return;

    const uint32_t quantity = g_pendingQuantity111.load(
        std::memory_order_relaxed);
    const uint32_t uin = currentPlayerQQ.load(std::memory_order_acquire);
    if (!ReceiveCall::IsReady() || uin == 0) {
        g_pendingItem111.store(itemId, std::memory_order_release);
        Logger::Out("[111收包] 收包入口或用户ID尚未就绪，暂不调用");
        return;
    }

    const ItemCallResult callResult = CallItem168And529(itemId, quantity);

    Logger::Out("[111收包] itemID=%u quantity=%u call168=%d call529=%d",
        itemId, quantity, callResult.called168 ? 1 : 0,
        callResult.called529 ? 1 : 0);
}

void PacketData::Recv::x82(uintptr_t& packetAddr)
{
    if (packetAddr == 0) return;
    const uint32_t currentNew = newItem.load(std::memory_order_acquire);
    const uint32_t currentOld = OldItem.load(std::memory_order_acquire);
    Pack82 records = {
        { 0x00, 0x00, 0x03, 0x00 },
        currentNew,
        0x01,
        currentOld,
        0x01,
        currentOld,
        0x00 };
    rw::Write(packetAddr, records);
}

void PacketData::Recv::x67(uintptr_t& packetAddr)
{
    (void)packetAddr;
}

void PacketData::Recv::x70(uintptr_t& packetAddr)
{
    (void)packetAddr;
    static std::atomic<bool> shown{ false };
    if (shown.load(std::memory_order_acquire)) return;

    static const std::string scriptUtf8 =
        u8"Win_ShowMsgBox(\"你好！欢迎使用鬼帝卡车！\\n请勿传播！用于非法用途！\\n/C03交流群：1087789889\")";

    if (LuaExecutor::Execute(scriptUtf8)) {
        shown.store(true, std::memory_order_release);
    }
}

void PacketData::Recv::x64(uintptr_t& packetAddr)
{
    if (packetAddr == 0) return;

    const std::vector<uint32_t> backpackItemIds =
        GetBackpackItemIdsSnapshot();
    const uint32_t activeNewItem = newItem.load(std::memory_order_acquire);
    std::string activeNickName;
    {
        std::lock_guard<std::mutex> lock(PacketData::profileDataMutex);
        activeNickName = NickName;
    }

    // 修改昵称颜色
    static constexpr std::array<uint8_t, 4> kColorBytes{ 0x0E, 0x00, 0xD0, 0x00 };
    rw::WriteRaw(packetAddr + 0x27, kColorBytes.data(), kColorBytes.size());

    // 1. 更新背包数量
    const uintptr_t backpackCountAddr = packetAddr + 0x156;
    const uint16_t currentItemCount = rw::Read<uint16_t>(backpackCountAddr);

    const size_t newItemsToAdd = backpackItemIds.size();
    const size_t newBackpackCount = static_cast<size_t>(currentItemCount) + newItemsToAdd;

    if (newBackpackCount > 65535) {
        return;
    }
    rw::Write(backpackCountAddr, static_cast<uint16_t>(newBackpackCount));

    // 2. 计算新物品的写入地址
    constexpr size_t recordSize = 0x17;
    const uintptr_t newItemsBaseAddr = backpackCountAddr + 2 + static_cast<uintptr_t>(currentItemCount) * recordSize;

    const uint32_t currentTime = CurrentUnixTime();

    if (!activeNickName.empty()) {
        const std::string gbk = ToGbkBytesBestEffort(activeNickName);
        if (!gbk.empty()) {
            WriteFixedLengthBytes(packetAddr + 0x35, gbk, 17);
        }
    }

    {
        const std::string noticeGbk = ToGbkBytesBestEffort(u8"免费版本,禁止倒卖！若上当受骗，与作者无关！\0");
        if (!noticeGbk.empty()) {
            WriteFixedLengthBytes(packetAddr + 0xA4, noticeGbk, 40);
        }
    }

    // 3. 构建记录表
    if (!backpackItemIds.empty()) {
        std::vector<Pack64> records;
        records.reserve(newItemsToAdd);
        for (const auto& item : backpackItemIds) {
            Pack64 mm = {
                item,
                {0x01, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF},
                (item == activeNewItem) ? static_cast<uint8_t>(0x01) : static_cast<uint8_t>(0x00),
                currentTime,
                {0}
            };
            records.push_back(mm);
        }

        rw::Write(newItemsBaseAddr, records);
    }

    rw::Write<uint8_t>(packetAddr + 0x4CA0C, 1); //红人？
    static constexpr std::array<uint8_t, 250> kRoyalInfo = {
        0x6b, 0xcd, 0x4a, 0x00, 0x06, 0x3a, 0x32, 0x00, 0x00, 0x87, 0x00, 0x00, 0x00, 0xf6, 0x09, 0x3c, 0x01, 0xdc, 0x2f, 0x00, 0x00, 0x87, 0x00, 0x00, 0x00, 0x00, 0x01, 0x03, 0x25, 0x04, 0x00, 0x00, 0xcb, 0x06, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x97, 0x00, 0x00, 0x00, 0x01, 0xdb, 0x2e, 0x00, 0x00, 0x0a, 0x87, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0xdd, 0x02, 0x00, 0x00, 0x06, 0x00, 0x00, 0x1d, 0x22, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3d, 0x09, 0x00, 0x00, 0x00, 0xea, 0xf0, 0x92, 0x67, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x6d, 0x12, 0x6a, 0x67, 0x00, 0x02, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x01, 0x92, 0x2b, 0x00, 0x00, 0x87, 0x00, 0x00, 0x00, 0x0a, 0x1f, 0xa5, 0x96, 0x6a, 0x00, 0x00, 0x00, 0x00, 0x00, 0x59, 0xb2, 0x02, 0x00, 0xad, 0x00, 0x00, 0x00, 0xff, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x39, 0x00, 0x00, 0x00, 0x1a, 0x4a, 0x01, 0x00, 0x42, 0x09, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1e, 0x00, 0x00, 0x00, 0x01, 0x01, 0x00, 0xe8, 0x03, 0x00, 0x00, 0x01, 0x01, 0x1a, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0xcb, 0x00, 0x00, 0x00, 0x9f, 0x86, 0x01, 0x00, 0xdd, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01
    };

    rw::WriteRaw(packetAddr + 0x4CF23, kRoyalInfo.data(), kRoyalInfo.size()); //皇族 贵族等信息
}

void PacketData::Recv::xA5(uintptr_t& packetAddr)
{
    (void)packetAddr;
}

void PacketData::Recv::xE4(uintptr_t& packetAddr)
{
    if (packetAddr == 0) return;
    std::vector<uint32_t> activeCars;
    std::vector<uint32_t> activeGems;
    {
        std::lock_guard<std::mutex> lock(PacketData::profileDataMutex);
        activeCars = carDatas;
        activeGems = gemDatas;
    }
    if (activeCars.empty()) return;

    // 1. 获取现有赛车数量
    const uint32_t currentCarCount = rw::Read<uint32_t>(packetAddr + 4);
    if (currentCarCount > 4096 || activeCars.size() > 4096) return;
    constexpr size_t carBlockSize = sizeof(PackE4);
    static_assert(carBlockSize == 0x30, "PackE4 size must be 0x30");

    // 2. 计算新赛车的起始地址
    const uintptr_t newCarBaseAddr = packetAddr + 8 + static_cast<uintptr_t>(currentCarCount) * carBlockSize;
    const bool useGems = PacketData::gemSwitch.load(std::memory_order_acquire);

    // 3. 批量构建并一次写入
    std::vector<PackE4> blocks;
    blocks.reserve(activeCars.size());
    for (uint32_t carId : activeCars) {
        PackE4 newCar{};
        newCar.carCode = carId;
        newCar.gemCapacity = 5;
        for (size_t j = 0; j < 5; ++j) {
            if (j <= 2) {
                newCar.gems[j].type = 0;
                newCar.gems[j].code = (useGems && j < activeGems.size()) ? activeGems[j] : 0;
            } else {
                newCar.gems[j].type = 1;
                newCar.gems[j].code = 0;
            }
        }
        blocks.push_back(newCar);
    }

    if (!rw::Write(newCarBaseAddr, blocks)) return;

    // 4. 更新数据包中的赛车总数
    const uint32_t newCarCount = currentCarCount + static_cast<uint32_t>(activeCars.size());
    rw::Write<uint32_t>(packetAddr + 4, newCarCount);
}

void PacketData::Recv::xA8(uintptr_t& packetAddr)
{
    (void)packetAddr;
}

void PacketData::Recv::x10F(uintptr_t& packetAddr)
{
    const uint32_t ownerQQ = currentPlayerQQ.load(std::memory_order_acquire);
    if (packetAddr == 0 || ownerQQ == 0 || skinDatas.empty())
    {
        return;
    }

    // 1. 获取当前记录计数并校验溢出
    const uint16_t carCount = rw::Read<uint16_t>(packetAddr + 0x6);
    const size_t newEntries = skinDatas.size();
    if (static_cast<size_t>(carCount) + newEntries > UINT16_MAX) {
        return;
    }

    static constexpr std::array<uint8_t, 60> kSkinFixedTemplate = {
        0x6A, 0x04, 0x01, 0x00, 0x00, 0x78, 0x00, 0x00, 0x1D, 0x00,
        0x1D, 0x00, 0x1D, 0x00, 0x1D, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x03, 0x03, 0x03,
        0x0A, 0x0A, 0x0A, 0x0A, 0x28, 0x00, 0x28, 0x00, 0x00, 0x00,
        0x1D, 0x00, 0x1D, 0x00, 0x0A, 0x00, 0xD1, 0x2F, 0x01, 0x00
    };
    constexpr size_t kEntryStride = 0x5A; // 90 bytes

    // 2. 一次性构造所有新皮肤记录，避免逐字段循环多次跨页写
    std::vector<uint8_t> batch(newEntries * kEntryStride, 0);
    for (size_t i = 0; i < newEntries; ++i)
    {
        uint8_t* dst = batch.data() + i * kEntryStride;
        std::memcpy(dst, &ownerQQ, sizeof(ownerQQ));
        std::memcpy(dst + 4, &skinDatas[i][0], sizeof(uint32_t)); // 车辆代码
        std::memcpy(dst + 8, kSkinFixedTemplate.data(), kSkinFixedTemplate.size());
        std::memcpy(dst + 68, &skinDatas[i][1], sizeof(uint32_t)); // 皮肤代码
        // dst + 72 .. dst + 87 已初始化为 0
    }

    const uintptr_t base = (packetAddr + 0x8) + (static_cast<uintptr_t>(carCount) * kEntryStride);
    if (!rw::WriteRaw(base, batch.data(), batch.size())) {
        return;
    }

    const uint16_t newCount = static_cast<uint16_t>(static_cast<size_t>(carCount) + newEntries);
    rw::Write<uint16_t>(packetAddr + 0x6, newCount);
}

void PacketData::Recv::x1FD(uintptr_t& packetAddr)
{
    const uint32_t ownerQQ = currentPlayerQQ.load(std::memory_order_acquire);
    const uint32_t activeNewItem = newItem.load(std::memory_order_acquire);
    if (packetAddr == 0 || ownerQQ == 0 || activeNewItem == 0)
    {
        return;
    }
    const uintptr_t base = packetAddr + 0x113;

    // 取玩家数量
    const uint8_t playerCount = rw::Read<uint8_t>(base);
    if (playerCount > 32) return;

    for (uint8_t i = 0; i < playerCount; ++i)
    {
        const uintptr_t recordBase = base + 1 + (static_cast<uintptr_t>(i) * 0x39);

        // 每条记录首 dword 作为匹配键
        const uint32_t recordQQ = rw::Read<uint32_t>(recordBase);
        Logger::Out("[Recv509] recordQQ2=%u currentPlayerQQ=%u", recordQQ, ownerQQ);
        if (recordQQ != ownerQQ)
            continue;
        rw::Write<uint32_t>(recordBase + 4, activeNewItem);
        break;
    }

    const uint8_t recordCount = rw::Read<uint8_t>(packetAddr + 0x796); //玩家数量
    if (recordCount > 32) return;
    const uintptr_t recordList = packetAddr + 0x797;

    static constexpr std::array<uint32_t, 6> kTailValues = {
        0x01, 0x00, 0x02, 0x00, 0x03, 0x00
    };
    for (uint8_t i = 0; i < recordCount; ++i)
    {
        const uintptr_t recordBase = recordList + (static_cast<uintptr_t>(i) * 0x23A);

        // 每条记录首 dword 作为匹配键
        const uint32_t recordQQ = rw::Read<uint32_t>(recordBase);
        Logger::Out("[Recv509] recordQQ=%u currentPlayerQQ=%u", recordQQ, ownerQQ);
        if (recordQQ != ownerQQ)
            continue;

        rw::Write<uint8_t>(recordBase + 0x219, 0x03);
        rw::WriteRaw(recordBase + 0x220, kTailValues.data(), sizeof(kTailValues));
        break;
    }
}

void PacketData::Recv::x235(uintptr_t& packetAddr)
{
    const uint32_t ownerQQ = currentPlayerQQ.load(std::memory_order_acquire);
    const uint32_t activeNewItem = newItem.load(std::memory_order_acquire);
    if (packetAddr == 0 || ownerQQ == 0 || activeNewItem == 0)
    {
        return;
    }
    const uintptr_t base = packetAddr + 0x9E6D;
    const uint16_t playerCount = rw::Read<uint16_t>(base);
    if (playerCount > 32) return;

    const uintptr_t recordsStart = base + 2;
    for (uint16_t i = 0; i < playerCount; ++i)
    {
        const uintptr_t recordBase = recordsStart + (static_cast<uintptr_t>(i) * 0x52);
        const uint32_t recordQQ = rw::Read<uint32_t>(recordBase);
        Logger::Out("[Recv565] recordQQ=%u currentPlayerQQ=%u", recordQQ, ownerQQ);
        if (recordQQ != ownerQQ)
            continue;
        rw::Write<uint32_t>(recordBase + 4, activeNewItem);
        rw::Write<uint32_t>(recordBase + 0x3C, 127616);
        break;
    }
}

void PacketData::Recv::x1F4(uintptr_t& packetAddr)
{
    (void)packetAddr;
}

void PacketData::Recv::x211(uintptr_t& packetAddr)
{
    (void)packetAddr;
}

intptr_t find_pattern_wildcard(const std::vector<uint8_t>& haystack,
    const std::vector<uint8_t>& pattern,
    const std::vector<uint8_t>& mask) {
    if (pattern.empty() || pattern.size() != mask.size()) return -1;
    if (haystack.size() < pattern.size()) return -1;
    for (size_t i = 0; i <= haystack.size() - pattern.size(); ++i) {
        bool match = true;
        for (size_t j = 0; j < pattern.size(); ++j) {
            if (mask[j] == 0x00) continue;          // 通配符
            if (haystack[i + j] != pattern[j]) {
                match = false;
                break;
            }
        }
        if (match) return static_cast<intptr_t>(i);
    }
    return -1;
}

std::vector<uint8_t> extract_bytes(const std::vector<uint8_t>& data,
    const std::vector<uint8_t>& pattern,
    const std::vector<uint8_t>& mask,
    intptr_t offset,
    size_t length) {
    const intptr_t pos = find_pattern_wildcard(data, pattern, mask);
    if (pos < 0) return {};

    const intptr_t start = pos + offset;
    if (start < 0 || static_cast<size_t>(start) + length > data.size())
        return {};

    return std::vector<uint8_t>(data.begin() + start,
        data.begin() + start + length);
}

bool patch_bytes(std::vector<uint8_t>& target,
    const std::vector<uint8_t>& pattern,
    const std::vector<uint8_t>& mask,
    intptr_t offset,
    const uint8_t* data,
    size_t dataSize) {
    const intptr_t pos = find_pattern_wildcard(target, pattern, mask);
    if (pos < 0) return false;

    const intptr_t start = pos + offset;
    if (start < 0 || static_cast<size_t>(start) + dataSize > target.size())
        return false;

    std::memcpy(target.data() + start, data, dataSize);
    return true;
}

struct BytePatternRule {
    std::vector<uint8_t> pattern;
    std::vector<uint8_t> mask;
    intptr_t offset;
};

static const std::vector<BytePatternRule> kLoginIdRules = {
    { { 0xAC, 0x00, 0xF5, 0xF5, 0xF5 }, { 0xFF, 0x00, 0xFF, 0xFF, 0xFF }, -4 },
    { { 0xAC, 0x00, 0xF5 },             { 0xFF, 0x00, 0xFF },             -4 }
};

static constexpr uint8_t kUserIdMarker[] = { 0x00, 0xBB, 0x71 };

struct UserIdField {
    size_t offset = 0;
    size_t length = 0;
    uint32_t value = 0;
};

struct EncodedUserId {
    std::array<uint8_t, 5> bytes{};
    size_t length = 0;
};

constexpr uint8_t compute_decode_user_id_byte(uint8_t value) noexcept
{
    value = static_cast<uint8_t>((value << 2) | (value >> 6));
    value = static_cast<uint8_t>(((value >> 1) & 0x55) | ((value & 0xD5) << 1));
    value ^= 0x82;
    value = static_cast<uint8_t>((value >> 6) | (value << 2));
    value = static_cast<uint8_t>(value + 0x35);
    value = static_cast<uint8_t>((value >> 5) | (value << 3));
    return static_cast<uint8_t>(value + 0x71);
}

constexpr std::array<uint8_t, 256> build_user_id_decode_table() noexcept
{
    std::array<uint8_t, 256> table{};
    for (unsigned int candidate = 0; candidate <= UINT8_MAX; ++candidate) {
        table[candidate] = compute_decode_user_id_byte(static_cast<uint8_t>(candidate));
    }
    return table;
}

constexpr std::array<uint8_t, 256> build_user_id_encode_table(
    const std::array<uint8_t, 256>& decodeTable) noexcept
{
    std::array<uint8_t, 256> table{};
    for (unsigned int candidate = 0; candidate <= UINT8_MAX; ++candidate) {
        table[decodeTable[candidate]] = static_cast<uint8_t>(candidate);
    }
    return table;
}

static constexpr auto kUserIdDecodeTable = build_user_id_decode_table();
static constexpr auto kUserIdEncodeTable = build_user_id_encode_table(kUserIdDecodeTable);

static EncodedUserId encode_user_id(uint32_t value) noexcept
{
    EncodedUserId encoded{};
    do {
        uint8_t decodedByte = static_cast<uint8_t>(value & 0x7F);
        value >>= 7;
        if (value != 0) decodedByte |= 0x80;

        encoded.bytes[encoded.length++] = kUserIdEncodeTable[decodedByte];
    } while (value != 0 && encoded.length < encoded.bytes.size());

    if (value != 0) {
        encoded.length = 0;
    }
    return encoded;
}

static bool decode_user_id(const uint8_t* encoded, size_t length, uint32_t& value) noexcept
{
    if (encoded == nullptr || length == 0 || length > 5) return false;

    uint32_t decodedValue = 0;
    for (size_t i = 0; i < length; ++i) {
        const uint8_t decodedByte = kUserIdDecodeTable[encoded[i]];
        const bool isLast = i + 1 == length;
        if ((!isLast && (decodedByte & 0x80) == 0) ||
            (isLast && (decodedByte & 0x80) != 0) ||
            (i == 4 && decodedByte > 0x0F)) {
            return false;
        }
        decodedValue |= static_cast<uint32_t>(decodedByte & 0x7F) << (i * 7);
    }

    value = decodedValue;
    return true;
}

static bool find_user_id_field(const std::vector<uint8_t>& data,
    size_t searchStart, UserIdField& field) noexcept
{
    if (data.size() < sizeof(kUserIdMarker) ||
        searchStart > data.size() - sizeof(kUserIdMarker)) {
        return false;
    }

    const uint8_t* const begin = data.data();
    const size_t limit = data.size() - sizeof(kUserIdMarker) + 1;
    size_t marker = searchStart;

    while (marker < limit) {
        const void* found = std::memchr(begin + marker, kUserIdMarker[0], limit - marker);
        if (found == nullptr) {
            return false;
        }
        marker = static_cast<const uint8_t*>(found) - begin;
        if (begin[marker + 1] == kUserIdMarker[1] &&
            begin[marker + 2] == kUserIdMarker[2]) {
            const size_t maxLength = (std::min)(marker, static_cast<size_t>(5));
            for (size_t length = maxLength; length > 0; --length) {
                const size_t offset = marker - length;
                uint32_t decodedValue = 0;
                if (decode_user_id(begin + offset, length, decodedValue)) {
                    field = { offset, length, decodedValue };
                    return true;
                }
            }
        }
        ++marker;
    }
    return false;
}

static size_t count_unique_user_ids(const std::vector<uint8_t>& data)
{
    // 551 单人多为 1 个账号，多人最多 8-20 个账号；固定小数组查重比 unordered_set 更快。
    std::array<uint32_t, 32> seen{};
    size_t uniqueCount = 0;
    size_t searchStart = 0;
    UserIdField field;
    while (find_user_id_field(data, searchStart, field)) {
        bool exists = false;
        for (size_t i = 0; i < uniqueCount; ++i) {
            if (seen[i] == field.value) {
                exists = true;
                break;
            }
        }
        if (!exists && uniqueCount < seen.size()) {
            seen[uniqueCount++] = field.value;
        } else if (!exists) {
            ++uniqueCount;
        }
        searchStart = field.offset + field.length + sizeof(kUserIdMarker);
    }
    return uniqueCount;
}

static bool write_551_payload_single_pass(uintptr_t packetAddr,
    uint16_t originalPayloadLength,
    const uint8_t* replacementBody,
    size_t replacementBodySize)
{
    if (replacementBody == nullptr || replacementBodySize > UINT16_MAX) {
        Logger::Out("[551 payload长度溢出 new=%zu]", replacementBodySize);
        return false;
    }
    const uint16_t payloadLength = static_cast<uint16_t>(replacementBodySize);
    const size_t framedLength = (std::max)(
        replacementBodySize + 2,
        static_cast<size_t>(originalPayloadLength) + 2);

    std::vector<uint8_t> framed(framedLength, 0);
    framed[0] = static_cast<uint8_t>(payloadLength & 0xFF);
    framed[1] = static_cast<uint8_t>((payloadLength >> 8) & 0xFF);
    std::memcpy(framed.data() + 2, replacementBody, replacementBodySize);

    if (!rw::WriteRaw(packetAddr + 0x0A, framed.data(), framed.size())) {
        Logger::Out("[551 写回失败 old=%u new=%u]", originalPayloadLength, payloadLength);
        return false;
    }
    return true;
}

static bool select_551_payload_OnePeople(uint32_t activeNewItem,
    const uint8_t*& payload, size_t& payloadSize)
{
    const uint32_t suitId = ShapeSuitID.load(std::memory_order_acquire);
    const uint32_t loadID = (suitId != 0) ? suitId : activeNewItem;
    //不同车切换时 先触发316 更新ShapeSuitID 再触发130 更新newItem
    //同车切换时 只触发316 更新ShapeSuitID
    //装备无皮肤时 只触发130 更新newItem

    const auto it = g_payloadTemplates.find(loadID);
    if (it != g_payloadTemplates.end())
    {
        payload = it->second.data;
        payloadSize = it->second.size;
    }
    else
    {
        if (PacketData::speed227.load(std::memory_order_acquire))
        {
            if (ContainsItemId(kSpeedSuperN2O, loadID))
            {
                payload = payload_127616;
                payloadSize = sizeof(payload_127616);
            }
            else if (ContainsItemId(kSpeedThere, loadID))
            {
                payload = payload_157778;
                payloadSize = sizeof(payload_157778);
            }
            else
            {
                payload = payload_163043;
                payloadSize = sizeof(payload_163043);
            }
        }
        else
        {
            // 开关关闭且没有匹配模板时，不处理当前 551。
            return false;
        }
    }

    return payload != nullptr && payloadSize >= 2;
}

static bool patch_all_user_ids(std::vector<uint8_t>& target,
    const EncodedUserId& replacement)
{
    uint32_t replacementValue = 0;
    if (!decode_user_id(replacement.bytes.data(), replacement.length, replacementValue)) {
        return false;
    }

    std::vector<UserIdField> fields;
    size_t searchStart = 0;
    UserIdField field;
    while (find_user_id_field(target, searchStart, field)) {
        fields.push_back(field);
        searchStart = field.offset + field.length + sizeof(kUserIdMarker);
    }
    if (fields.empty()) return false;

    std::vector<uint8_t> rebuilt;
    rebuilt.reserve(target.size() + fields.size());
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
    return true;
}

static std::vector<uint8_t> extract_bytes_any(const std::vector<uint8_t>& data,
    const std::vector<BytePatternRule>& rules,
    size_t length) {
    for (const auto& rule : rules) {
        auto result = extract_bytes(data, rule.pattern, rule.mask, rule.offset, length);
        if (!result.empty()) {
            return result;
        }
    }
    return {};
}

static bool patch_bytes_any(std::vector<uint8_t>& target,
    const std::vector<BytePatternRule>& rules,
    const uint8_t* data,
    size_t dataSize) {
    for (const auto& rule : rules) {
        if (patch_bytes(target, rule.pattern, rule.mask, rule.offset, data, dataSize)) {
            return true;
        }
    }
    return false;
}

static bool init_or_patch_login_user_id(uint32_t ownerQQ,
    const EncodedUserId& encodedUserId,
    const std::vector<uint8_t>& source,
    std::vector<uint8_t>& target)
{
    if (ownerQQ == 0 || encodedUserId.length == 0) {
        return false;
    }

    std::array<uint8_t, 4> loginBytes{};
    {
        std::lock_guard<std::mutex> lock(g_loginIdMutex);
        if (!g_cachedLoginId.valid || g_cachedLoginId.ownerQQ != ownerQQ) {
            const std::vector<uint8_t> extracted =
                extract_bytes_any(source, kLoginIdRules, loginBytes.size());
            if (extracted.size() != loginBytes.size()) {
                Logger::Out("[551 LoginID提取失败]");
                return false;
            }
            std::memcpy(g_cachedLoginId.bytes.data(), extracted.data(), loginBytes.size());
            g_cachedLoginId.ownerQQ = ownerQQ;
            g_cachedLoginId.valid = true;
        }
        loginBytes = g_cachedLoginId.bytes;
    }

    const bool loginOk = patch_bytes_any(target, kLoginIdRules, loginBytes.data(), loginBytes.size());
    const bool userOk = patch_all_user_ids(target, encodedUserId);

    if (PacketData::hasLogSwitch.load(std::memory_order_relaxed)) {
        uint32_t userValue = 0;
        decode_user_id(encodedUserId.bytes.data(), encodedUserId.length, userValue);
        Logger::Out("[551 LoginID/UserID替换 login=%s userEncrypted=%s userValue=%u loginOk=%d userOk=%d]",
            bytes_to_hex_string(loginBytes.data(), loginBytes.size()).c_str(),
            bytes_to_hex_string(encodedUserId.bytes.data(), encodedUserId.length).c_str(),
            userValue,
            loginOk ? 1 : 0,
            userOk ? 1 : 0);
    }

    if (!loginOk) Logger::Out("[551 LoginID模板替换失败]");
    if (!userOk) Logger::Out("[551 UserID模板替换失败]");

    uint32_t targetKartId = PacketData::newItem.load(std::memory_order_acquire);
    if (targetKartId == 0) {
        targetKartId = KartItemID.load(std::memory_order_acquire);
    }
    if (targetKartId == 0) {
        size_t ownerUserOffset = static_cast<size_t>(-1);
        size_t uinSearch = 0;
        UserIdField uinField{};
        while (find_user_id_field(source, uinSearch, uinField)) {
            if (uinField.value == ownerQQ) {
                ownerUserOffset = uinField.offset;
                break;
            }
            uinSearch = uinField.offset + uinField.length + sizeof(kUserIdMarker);
        }
        targetKartId = KartIdPatch::ExtractForOwner(source, ownerUserOffset);
    }

    bool kartOk = true;
    size_t patchedKartCount = 0;
    if (targetKartId != 0) {
        kartOk = KartIdPatch::PatchAll(target, targetKartId, &patchedKartCount);
        if (PacketData::hasLogSwitch.load(std::memory_order_relaxed)) {
            Logger::Out("[551 KartID替换 kartId=%u patchedCount=%zu kartOk=%d]",
                targetKartId, patchedKartCount, kartOk ? 1 : 0);
        }
        if (!kartOk) {
            Logger::Out("[551 KartID模板替换失败 kartId=%u]", targetKartId);
        }
    }

    return loginOk && userOk && kartOk;
}

static bool replace_551_with_single_payload(uintptr_t packetAddr,
    uint32_t packetLength,
    uint16_t originalPayloadLength,
    const std::vector<uint8_t>& sourcePayload,
    uint32_t ownerQQ,
    const EncodedUserId& encodedUserId)
{
    if (sourcePayload.empty()) {
        return false;
    }

    const uint8_t* targetPayload = nullptr;
    size_t targetPayloadSize = 0;
    if (!select_551_payload_OnePeople(
        PacketData::newItem.load(std::memory_order_acquire),
        targetPayload, targetPayloadSize)) {
        return false;
    }

    std::vector<uint8_t> after_payload(targetPayload, targetPayload + targetPayloadSize);
    if (!init_or_patch_login_user_id(ownerQQ, encodedUserId, sourcePayload, after_payload)) {
        return false;
    }
    if (after_payload.size() < 2) {
        Logger::Out("[551 payload长度无效 size=%d]",
            static_cast<int>(after_payload.size()));
        return false;
    }

    const size_t newBodySize = after_payload.size() - 2;
    if (packetLength != 0 && newBodySize + 0x0C > packetLength) {
        Logger::Out("[551 提示: 新包体大于原始接收长度 origLen=%u newBody=%zu]",
            packetLength, newBodySize);
    }

    return write_551_payload_single_pass(
        packetAddr, originalPayloadLength, after_payload.data() + 2, newBodySize);
}

enum class Performance551Mode
{
    Unknown = 0,
    Single = 1,
    Multiplayer = 2
};

static Performance551Mode classify_551_payload(const std::vector<uint8_t>& payload,
    size_t& uniqueUserCount)
{
    uniqueUserCount = count_unique_user_ids(payload);
    if (uniqueUserCount > 1) return Performance551Mode::Multiplayer;
    if (uniqueUserCount == 1) return Performance551Mode::Single;
    return Performance551Mode::Unknown;
}

static void handle_551_performance(uintptr_t packetAddr, uint32_t packetLength)
{
    if (packetAddr == 0) return;

    const uint32_t ownerQQ = PacketData::currentPlayerQQ.load(std::memory_order_acquire);
    if (ownerQQ == 0) {
        Logger::Out("[551 currentPlayerQQ未初始化]");
        return;
    }

    const EncodedUserId encodedUserId = encode_user_id(ownerQQ);
    if (encodedUserId.length == 0) {
        Logger::Out("[551 currentPlayerQQ转UserID失败 value=%u]", ownerQQ);
        return;
    }

    if (packetLength != 0 && packetLength < 0x0C) {
        Logger::Out("[551 包长度过短 packetLength=%u]", packetLength);
        return;
    }

    const uint16_t datalen = rw::Read<uint16_t>(packetAddr + 0x0A);
    if (datalen == 0) {
        return;
    }
    if (packetLength != 0 && static_cast<size_t>(datalen) + 0x0C > packetLength) {
        Logger::Out("[551 datalen越界拦截 datalen=%u packetLength=%u]", datalen, packetLength);
        return;
    }

    const std::vector<uint8_t> sourcePayload =
        rw::ReadBytes(packetAddr + 0x0C, datalen);
    if (sourcePayload.empty()) {
        return;
    }

    size_t uniqueUserCount = 0;
    const Performance551Mode mode =
        classify_551_payload(sourcePayload, uniqueUserCount);
    Logger::Out("[551调试 datalen=%d uniqueUserCount=%d mode=%d]",
        datalen, static_cast<int>(uniqueUserCount), static_cast<int>(mode));

    if (mode == Performance551Mode::Unknown) {
        return;
    }

    replace_551_with_single_payload(
        packetAddr, packetLength, datalen, sourcePayload, ownerQQ, encodedUserId);
}

///////////////////////////

void PacketData::Recv::x227(uintptr_t& packetAddr, uint32_t packetLength)
{
#if VMP_DEBUG
#if defined(VMP_DEBUG)
    VMProtectBeginUltra("554");
#endif
#endif
    handle_551_performance(packetAddr, packetLength);
#if VMP_DEBUG
#if defined(VMP_DEBUG)
    VMProtectEnd();
#endif
#endif
}

void PacketData::Recv::x38B(uintptr_t& packetAddr, uint32_t packetLength)
{
    GemSync::Gems parsed{};
    const uint32_t owner = currentPlayerQQ.load(std::memory_order_acquire);
    bool matched = false;
    const bool gemEnabled = PacketData::gemSwitch.load(std::memory_order_acquire);
    const bool logEnabled = PacketData::hasLogSwitch.load(std::memory_order_relaxed);
    if (gemEnabled && packetAddr != 0 && packetLength >= 4) {
        // The decoded object is at most 0x418 bytes. Never trust packet counts
        // to drive arbitrary reads, and publish the complete snapshot at once.
        const auto bytes = rw::ReadBytes(packetAddr,
            (std::min)(static_cast<size_t>(packetLength), size_t{0x418}));
        matched = GemSync::Parse(bytes.data(), bytes.size(), owner, parsed);
        if (logEnabled && bytes.size() >= 4) {
            const uint32_t players = GemSync::Read32(bytes.data());
            if (players <= GemSync::kMaxPlayers &&
                players <= (bytes.size() - 4) / GemSync::kPlayerStride) {
                for (uint32_t i = 0; i < players; ++i) {
                    const auto* player = bytes.data() + 4 + i * GemSync::kPlayerStride;
                    if (GemSync::Read32(player) != owner) continue;
                    const uint32_t gems = GemSync::Read32(player + 8);
                    Logger::Out("[GemSync907Raw] playerIndex=%u playerField4=%u gemCount=%u snapshotBytes=%u",
                        i, GemSync::Read32(player + 4), gems,
                        static_cast<unsigned>(bytes.size()));
                    for (uint32_t j = 0; j < (std::min)(gems, GemSync::kMaxGems); ++j) {
                        const auto* entry = player + GemSync::kEntryOffset + j * 8;
                        const uint32_t first = GemSync::Read32(entry);
                        const uint32_t second = GemSync::Read32(entry + 4);
                        Logger::Out("[GemSync907Entry] slot=%u first=%u second=%u categoryFirst=%u categorySecond=%u",
                            j, first, second, GemSync::Category(first), GemSync::Category(second));
                    }
                }
            }
        }
    }
    {
        std::lock_guard<std::mutex> lock(g_gemSyncMutex);
        g_serverGems = parsed;
        g_gemOwner = matched ? owner : 0;
    }
    if (logEnabled) {
        Logger::Out("[GemSync907] length=%u matched=%u count=%u gems=%u,%u,%u,%u,%u,%u,%u,%u",
            packetLength, matched ? 1u : 0u,
            packetAddr && packetLength >= 4 ? rw::Read<uint32_t>(packetAddr) : 0,
            parsed[1], parsed[2], parsed[3], parsed[4], parsed[5], parsed[6], parsed[7], parsed[8]);
    }
}

void PacketData::Recv::x3B4(uintptr_t& packetAddr)
{
    if (packetAddr == 0) return;
    rw::Write<uint8_t>(packetAddr + 0x4, 0x7);
    rw::Write<uint8_t>(packetAddr + 0x108, 0x5A);
}

void PacketData::Recv::x4E8A(uintptr_t& packetAddr)
{
    if (packetAddr == 0) return;
    static constexpr std::array<uint8_t, 20> ss = {
        0x07, 0x00, 0x5A, 0x00,
        0x07, 0x17, 0x00, 0x00,
        0xF6, 0x85, 0xB5, 0x7B,
        0x00, 0x00, 0x00, 0x00,
        0x01, 0x00, 0x00, 0x00
    };
    rw::WriteRaw(packetAddr + 0xE, ss.data(), ss.size());
}

void PacketData::Recv::x358A(uintptr_t& packetAddr)
{
    const uint32_t ownerQQ = currentPlayerQQ.load(std::memory_order_acquire);
    if (packetAddr == 0 || ownerQQ == 0)
    {
        return;
    }
    std::vector<uint32_t> activeCars;
    {
        std::lock_guard<std::mutex> lock(PacketData::profileDataMutex);
        activeCars = carDatas;
    }
    if (activeCars.empty()) return;

    const uint16_t kartCount = rw::Read<uint16_t>(packetAddr + 0x4);
    if (static_cast<size_t>(kartCount) + activeCars.size() > UINT16_MAX) {
        return;
    }

    rw::Write<uint32_t>(packetAddr, ownerQQ);
    const uint16_t newKartCount = static_cast<uint16_t>(kartCount + activeCars.size());
    rw::Write<uint16_t>(packetAddr + 0x4, newKartCount);

    uintptr_t basepacketAddr = packetAddr + 0x6 + static_cast<uintptr_t>(kartCount) * 0x509;

    for (size_t i = 0; i < activeCars.size(); i++)
    {
        rw::Write<uint32_t>(basepacketAddr + 0x00, activeCars[i]);
        rw::Write<uint32_t>(basepacketAddr + 0x62, activeCars[i]);
        rw::Write<uint32_t>(basepacketAddr + 0x62 + 0x4, 4);
        rw::Write<uint32_t>(basepacketAddr + 0x62 + 0x4 * 6, 1);
        rw::Write<uint32_t>(basepacketAddr + 0x62 + 0x4 * 8, 1);
        basepacketAddr += 0x509;
    }
}

void PacketData::Recv::x320(uintptr_t& packetAddr) //800 宝石发动配置
{
    if (packetAddr == 0 || !PacketData::gemSwitch.load(std::memory_order_relaxed)) return;
    /*
    - `+0xD1` `dword` = `0x00000054`
        - 循环 `base= + 0xD5`，`stride=0x18`
    */
}

void PacketData::Recv::x6EFC(uintptr_t& packetAddr)//28412 星标置顶
{
    if (packetAddr == 0) return;
    rw::Write<uint32_t>(packetAddr + 0xC, 1);
    const uint32_t existingCount = rw::Read<uint32_t>(packetAddr + 0x14);
    if (existingCount > 1024) return;
    constexpr uint32_t newCount = 1;

    rw::Write<uint32_t>(packetAddr + 0x14, newCount + existingCount);

    uintptr_t newAddr1 = packetAddr + 0x18 + static_cast<uintptr_t>(existingCount) * 4;
    for (size_t i = 0; i < newCount; i++)
    {
        rw::Write<uint32_t>(newAddr1, 129099);
        newAddr1 += 4;
    }

    rw::Write<uint32_t>(packetAddr + 0x116, newCount + existingCount);
    uintptr_t newAddr2 = packetAddr + 0x11A + static_cast<uintptr_t>(existingCount) * 4;
    for (size_t i = 0; i < newCount; i++)
    {
        rw::Write<uint32_t>(newAddr2, 129099);
        newAddr2 += 4;
    }

    rw::Write<uint32_t>(packetAddr + 0x4B4, 24);
    rw::Write<uint32_t>(packetAddr + 0x4B8, 120);
}

void PacketData::Recv::x13C(uintptr_t& packetAddr) //316
{
    const uint32_t ownerQQ = currentPlayerQQ.load(std::memory_order_acquire);
    if (packetAddr == 0 || ownerQQ == 0)
    {
        return;
    }
    const uint32_t kartId = KartItemID.load(std::memory_order_acquire);
    const uint32_t suitId = ShapeSuitID.load(std::memory_order_acquire);
    rw::Write<uint16_t>(packetAddr, 0);
    rw::Write<uint32_t>(packetAddr + 203, kartId);
    rw::Write<uint32_t>(packetAddr + 232, suitId);
    rw::Write<uint32_t>(packetAddr + 236, ownerQQ);
    rw::Write<uint32_t>(packetAddr + 240, kartId);
    rw::Write<uint32_t>(packetAddr + 304, suitId);
}

void PacketData::Recv::x13F(uintptr_t& packetAddr) //319
{
    (void)packetAddr;
}

void PacketData::Recv::x1B5(uintptr_t& packetAddr) //319
{
    (void)packetAddr;
}

void PacketData::Recv::x1A5(uintptr_t& packetAddr) //421 仓库列表 这里的物品有皮肤槽
{
    if (packetAddr == 0) return;
    std::vector<uint32_t> activeItems;
    {
        std::lock_guard<std::mutex> lock(PacketData::profileDataMutex);
        activeItems = itemDatas;
    }
    if (activeItems.empty()) return;

    const uintptr_t backpackCountAddr = packetAddr;
    const uint16_t currentItemCount = rw::Read<uint16_t>(backpackCountAddr);

    const size_t newItemsToAdd = activeItems.size();
    const size_t newBackpackCount = static_cast<size_t>(currentItemCount) + newItemsToAdd;

    if (newBackpackCount > 65535) {
        return;
    }
    rw::Write(backpackCountAddr, static_cast<uint16_t>(newBackpackCount));

    constexpr size_t recordSize = 0x17;
    const uintptr_t newItemsBaseAddr = backpackCountAddr + 2 + static_cast<uintptr_t>(currentItemCount) * recordSize;
    const uint32_t currentTime = CurrentUnixTime();

    std::vector<Pack64> records;
    records.reserve(newItemsToAdd);
    for (const auto& item : activeItems) {
        Pack64 mm = {
            item,
            {0x01, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF},
            0x00,
            currentTime,
            {0}
        };
        records.push_back(mm);
    }

    rw::Write(newItemsBaseAddr, records);
}

void PacketData::Recv::x1A4(uintptr_t& packetAddr) //仓库状态
{
    if (packetAddr == 0) return;
    rw::Write<uint16_t>(packetAddr, 300);
}
