#ifndef __FILER_H__
#define __FILER_H__

#include "framework.h"
#include <ShlObj.h>

 std::string ToGbkBytesBestEffort(const std::string& input);
 void WriteFixedLengthBytes(uintptr_t addr, const std::string& bytes, size_t fixedLen);
 void LogRecvPrefixSnapshot(uint16_t packetId, const char* stage, uintptr_t packetAddr, uint32_t usedLength);
 std::vector<uint8_t> ReadBytesSafe(uintptr_t addr, uint32_t len);
class Config : public CSingleton<Config>
{
    friend class CSingleton<Config>;
private:
    std::mutex m_mutex;
    std::string s_filePath;
    long HexStringToLong(const std::string& hexStr);
    
    // 辅助：分割字符串
    std::vector<std::string> Split(const std::string& str, char delimiter);

public:
    std::string GetDesktopPath() const;
    std::filesystem::path GetDesktopPathNative() const;

    void Install(const std::string& filePath);

    // 配置项不存在时写入默认值；已有值（包括空值）不会被覆盖。
    bool EnsureValue(const std::string& section, const std::string& key,
        const std::string& defaultValue);


    // 读取列表 (逗号分隔)
    std::vector<std::string> Read(const std::string& section, const std::string& key);
    
    // 读取单个字符串
    std::string ReadSingleString(const std::string& section, const std::string& key);

    // 读取整数
    int ReadInt(const std::string& section, const std::string& key, int defaultValue = 0);

    // 读取布尔值 (约定 "true" 或 "1" 为真)
    bool ReadBool(const std::string& section, const std::string& key, bool defaultValue = false);

    // 写入布尔值，供运行时设置界面实时保存。
    bool WriteBool(const std::string& section, const std::string& key, bool value);
    bool WriteString(const std::string& section, const std::string& key,
        const std::string& value);
};

#endif
