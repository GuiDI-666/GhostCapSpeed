#include "Filer.h"

namespace fs = std::filesystem;

static std::string NowTimeString() {
    auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    struct tm tm;
    localtime_s(&tm, &now);
    char timeBuf[64];
    strftime(timeBuf, sizeof(timeBuf), "%Y-%m-%d %H:%M:%S", &tm);
    return std::string(timeBuf);
}

static void TrimInPlace(std::string& text) {
    const size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        text.clear();
        return;
    }
    const size_t last = text.find_last_not_of(" \t\r\n");
    text.erase(last + 1);
    if (first > 0) {
        text.erase(0, first);
    }
}

static std::string ReadIniStringDynamic(const std::string& filePath,
    const std::string& section, const std::string& key,
    const char* defaultValue) {
    if (filePath.empty() || section.empty() || key.empty()) return {};
    constexpr size_t kMaxIniBuffer = 262144;
    size_t capacity = 4096;
    for (;;) {
        std::string buffer(capacity, '\0');
        const DWORD copied = GetPrivateProfileStringA(
            section.c_str(), key.c_str(), defaultValue,
            buffer.data(), static_cast<DWORD>(buffer.size()),
            filePath.c_str());
        if (copied < buffer.size() - 1 || capacity >= kMaxIniBuffer) {
            buffer.resize(copied);
            return buffer;
        }
        capacity *= 2;
    }
}

std::vector<uint8_t> ReadBytesSafe(uintptr_t addr, uint32_t len)
{
    if (addr == 0 || len == 0)
    {
        return {};
    }

    try
    {
        return rw::Read<std::vector<uint8_t>>(addr, len);
    }
    catch (...)
    {
        return {};
    }
}

static uint64_t Fnva64(const std::vector<uint8_t>& data) {
    static constexpr uint64_t kOffset = 14695981039346656037ull;
    static constexpr uint64_t kPrime = 1099511628211ull;
    uint64_t hash = kOffset;
    for (uint8_t b : data) {
        hash ^= static_cast<uint64_t>(b);
        hash *= kPrime;
    }
    return hash;
}
void LogRecvPrefixSnapshot(uint16_t packetId, const char* stage, uintptr_t packetAddr, uint32_t usedLength) {
    constexpr uint32_t kMaxDumpLength = 16u * 1024u * 1024u;
    if (packetAddr == 0 || usedLength == 0 || usedLength > kMaxDumpLength) return;

    const std::vector<uint8_t> bytes = ReadBytesSafe(packetAddr, usedLength);
    if (bytes.size() != usedLength) return;

    const uint64_t hash = Fnva64(bytes);
    const std::string stageName = stage && *stage ? stage : "Unknown";
    const fs::path dumpPath = Config::GetInstance().GetDesktopPathNative() / L"RecvPrefixSnapshots.txt";

    static std::mutex dumpMutex;
    std::lock_guard<std::mutex> lock(dumpMutex);

    // 恢复原有格式：所有消息按一条记录一行追加到同一个文本文件。
    std::ofstream file(dumpPath, std::ios::app);
    if (!file.is_open()) return;

    file << "ID:" << std::dec << packetId
        << " Time:" << NowTimeString()
        << " Stage:" << stageName
        << " PrefixLen:" << std::dec << usedLength
        << " UsedLen:" << std::dec << usedLength
        << " Hash:0x" << std::hex << std::uppercase << hash
        << " BaseAddr:0x" << std::hex << std::uppercase << packetAddr
        << " Data:";

    static constexpr char kHexDigits[] = "0123456789ABCDEF";
    for (size_t i = 0; i < bytes.size(); ++i) {
        const uint8_t value = bytes[i];
        const char encoded[] = {
            kHexDigits[value >> 4],
            kHexDigits[value & 0x0F],
            i + 1 < bytes.size() ? ' ' : '\n'
        };
        file.write(encoded, sizeof(encoded));
    }
}


static std::wstring MultiByteToWide(UINT codePage, const std::string& input) {
    if (input.empty()) return {};
    int required = ::MultiByteToWideChar(codePage, MB_ERR_INVALID_CHARS, input.data(), static_cast<int>(input.size()), nullptr, 0);
    if (required <= 0) return {};
    std::wstring wide(static_cast<size_t>(required), L'\0');
    int written = ::MultiByteToWideChar(codePage, MB_ERR_INVALID_CHARS, input.data(), static_cast<int>(input.size()), wide.data(), required);
    if (written != required) return {};
    return wide;
}

static std::string WideToMultiByte(UINT codePage, const std::wstring& input) {
    if (input.empty()) return {};
    int required = ::WideCharToMultiByte(codePage, WC_NO_BEST_FIT_CHARS, input.data(), static_cast<int>(input.size()), nullptr, 0, nullptr, nullptr);
    if (required <= 0) return {};
    std::string out(static_cast<size_t>(required), '\0');
    int written = ::WideCharToMultiByte(codePage, WC_NO_BEST_FIT_CHARS, input.data(), static_cast<int>(input.size()), out.data(), required, nullptr, nullptr);
    if (written != required) return {};
    return out;
}


std::string ToGbkBytesBestEffort(const std::string& input) {
    if (input.empty()) return {};
    std::wstring wide = MultiByteToWide(CP_UTF8, input);
    if (wide.empty()) wide = MultiByteToWide(CP_ACP, input);
    if (wide.empty()) return {};
    return WideToMultiByte(936, wide);
}


void WriteFixedLengthBytes(uintptr_t addr, const std::string& bytes, size_t fixedLen) {
    if (fixedLen == 0 || addr == 0) return;
    if (fixedLen <= 64) {
        std::array<uint8_t, 64> out{};
        const size_t copyLen = (std::min)(fixedLen, bytes.size());
        if (copyLen > 0) std::memcpy(out.data(), bytes.data(), copyLen);
        rw::WriteRaw(addr, out.data(), fixedLen);
        return;
    }
    std::vector<uint8_t> out(fixedLen, 0);
    const size_t copyLen = (std::min)(fixedLen, bytes.size());
    if (copyLen > 0) memcpy(out.data(), bytes.data(), copyLen);
    rw::Write(addr, out);
}

long Config::HexStringToLong(const std::string& hexStr)
{
    long value = 0;
    try {
        value = std::stoul(hexStr, nullptr, 16);
    } catch (const std::exception& e) {
        Logger::Out(XORSTR("十六进制字符串转换失败: %s"), e.what());
    }
    return value;
}

std::vector<std::string> Config::Split(const std::string& str, char delimiter)
{
    std::vector<std::string> tokens;
    std::string token;
    std::istringstream tokenStream(str);
    while (std::getline(tokenStream, token, delimiter)) {
        TrimInPlace(token);
        if (!token.empty()) {
            tokens.push_back(std::move(token));
        }
    }
    return tokens;
}

std::filesystem::path Config::GetDesktopPathNative() const
{
    static const fs::path cachedDesktop = []() -> fs::path {
        fs::path desktopPath;
        PWSTR widePath = nullptr;
        if (SUCCEEDED(::SHGetKnownFolderPath(FOLDERID_Desktop, 0, NULL, &widePath)) && widePath != nullptr) {
            desktopPath = widePath;
            ::CoTaskMemFree(widePath);
        } else {
            wchar_t* profilePath = nullptr;
            size_t profilePathLength = 0;
            if (_wdupenv_s(&profilePath, &profilePathLength, L"USERPROFILE") == 0 && profilePath != nullptr) {
                desktopPath = fs::path(profilePath) / L"Desktop";
            }
            free(profilePath);
        }

        if (desktopPath.empty() || !fs::exists(desktopPath)) {
            return fs::path(L".");
        }
        return desktopPath;
    }();
    return cachedDesktop;
}

std::string Config::GetDesktopPath() const
{
    static const std::string cachedUtf8 = [this]() -> std::string {
        const std::wstring wide = GetDesktopPathNative().wstring();
        std::string utf8 = WideToMultiByte(CP_UTF8, wide);
        if (utf8.empty()) return ".";
        if (utf8.back() != '\\') utf8.push_back('\\');
        return utf8;
    }();
    return cachedUtf8;
}

void Config::Install(const std::string& filePath)
{
    if (filePath.empty())
        return;
    std::lock_guard<std::mutex> lock(m_mutex);
    s_filePath = filePath;
}

bool Config::EnsureValue(const std::string& section, const std::string& key,
    const std::string& defaultValue)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (s_filePath.empty() || section.empty() || key.empty()) return false;

    // 使用不可能成为正常配置值的标记区分“键不存在”和“键值为空”。
    static constexpr char missingMarker[] = "{GUIDISPEED-MISSING-7E6D2A91}";
    char buffer[64]{};
    GetPrivateProfileStringA(section.c_str(), key.c_str(), missingMarker,
        buffer, static_cast<DWORD>(sizeof(buffer)), s_filePath.c_str());
    if (strcmp(buffer, missingMarker) != 0) return true;

    return WritePrivateProfileStringA(section.c_str(), key.c_str(),
        defaultValue.c_str(), s_filePath.c_str()) != FALSE;
}


std::vector<std::string> Config::Read(const std::string& section, const std::string& key)
{
    std::vector<std::string> resultVec;
    std::string value;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (s_filePath.empty()) return resultVec;
        value = ReadIniStringDynamic(s_filePath, section, key, "");
    }
    // 移除行尾注释
    const size_t commentPos = value.find(';');
    if (commentPos != std::string::npos) {
        value.resize(commentPos);
    }
    TrimInPlace(value);

    if (!value.empty()) {
        resultVec = Split(value, ',');
    }
    return resultVec;
}

std::string Config::ReadSingleString(const std::string& section, const std::string& key)
{
    std::string value;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (s_filePath.empty()) return "";
        value = ReadIniStringDynamic(s_filePath, section, key, "");
    }
    // 移除行尾注释
    const size_t commentPos = value.find(';');
    if (commentPos != std::string::npos) {
        value.resize(commentPos);
    }
    TrimInPlace(value);

    return value;
}

int Config::ReadInt(const std::string& section, const std::string& key, int defaultValue)
{
    std::string value = ReadSingleString(section, key);
    if (value.empty()) return defaultValue;
    try {
        // 支持十六进制 (0x) 或十进制
        return std::stoi(value, nullptr, 0);
    } catch (...) {
        return defaultValue;
    }
}

bool Config::ReadBool(const std::string& section, const std::string& key, bool defaultValue)
{
    std::string value;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (s_filePath.empty()) return defaultValue;
        value = ReadIniStringDynamic(
            s_filePath, section, key, defaultValue ? "true" : "false");
    }
    TrimInPlace(value);
    if (value.empty()) return defaultValue;

    const char first = static_cast<char>(tolower(
        static_cast<unsigned char>(value[0])));
    if (first == 't' || first == '1') return true;
    return false;
}

bool Config::WriteBool(const std::string& section, const std::string& key,
    bool value)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (s_filePath.empty() || section.empty() || key.empty()) return false;
    return WritePrivateProfileStringA(section.c_str(), key.c_str(),
        value ? "true" : "false", s_filePath.c_str()) != FALSE;
}

bool Config::WriteString(const std::string& section, const std::string& key,
    const std::string& value)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (s_filePath.empty() || section.empty() || key.empty()) return false;
    return WritePrivateProfileStringA(section.c_str(), key.c_str(),
        value.c_str(), s_filePath.c_str()) != FALSE;
}
