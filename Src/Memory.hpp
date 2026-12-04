#ifndef __MEMORY_H__
#define __MEMORY_H__

#include <iomanip>

class rw
{
    private:
    static constexpr size_t kMaxSafeTransferSize = 64u * 1024u * 1024u;

    rw() = default;
    ~rw() = default;
    rw(const rw&) = delete;
    rw& operator=(const rw&) = delete;
    rw(rw&&) = delete;
    rw& operator=(rw&&) = delete;

    private:
    static bool SafeMemcpy(void* dst, const void* src, size_t size) {
        if (dst == nullptr || src == nullptr || size == 0) return false;
        __try {
            memcpy(dst, src, size);
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    static bool SafeMemset(void* dst, int value, size_t size) {
        if (dst == nullptr || size == 0) return false;
        __try {
            memset(dst, value, size);
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    static bool IsExecutableProtection(DWORD protect) {
        const DWORD base = protect & 0xFFu;
        return base == PAGE_EXECUTE || base == PAGE_EXECUTE_READ ||
               base == PAGE_EXECUTE_READWRITE || base == PAGE_EXECUTE_WRITECOPY;
    }
    static std::string BytesToHexString(const uint8_t* data, size_t size, bool withSpace = false) {
        static const char* hexDigits = "0123456789ABCDEF";
        std::string hex;
        hex.reserve(size * (withSpace ? 3 : 2));

        for (size_t i = 0; i < size; ++i) {
            uint8_t b = data[i];
            hex.push_back(hexDigits[(b >> 4) & 0x0F]);
            hex.push_back(hexDigits[b & 0x0F]);

            if (withSpace && i + 1 < size) {
                hex.push_back(' ');
            }
        }
        return hex;
    }
    static std::wstring BytesToHexWString(const uint8_t* data, size_t size, bool withSpace = false) {
        static const wchar_t* hexDigits = L"0123456789ABCDEF";
        std::wstring hex;
        hex.reserve(size * (withSpace ? 3 : 2));

        for (size_t i = 0; i < size; ++i) {
            uint8_t b = data[i];
            hex.push_back(hexDigits[(b >> 4) & 0x0F]);
            hex.push_back(hexDigits[b & 0x0F]);

            if (withSpace && i + 1 < size) {
                hex.push_back(L' ');
            }
        }
        return hex;
    }
    static std::vector<uint8_t> HexStringToBytes(const std::string& str) {
        std::vector<uint8_t> bytes;
        std::string clean;
        clean.reserve(str.size());

        // 去掉空格
        for (char c : str) {
            if (!isspace(static_cast<unsigned char>(c)))
                clean.push_back(c);
        }

        // 确保字符数量为偶数
        if (clean.size() % 2 != 0) return bytes;

        // 每两个字符转成一个字节
        for (size_t i = 0; i < clean.size(); i += 2) {
            try {
                uint8_t byte = static_cast<uint8_t>(std::stoul(clean.substr(i, 2), nullptr, 16));
                bytes.push_back(byte);
            } catch (const std::exception&) {
                return {};
            }
        }
        return bytes;
    }
    static bool IsHexString(const std::string& str) {
        for (char c : str) {
            if (isspace(static_cast<unsigned char>(c))) continue;
            if (!isxdigit(static_cast<unsigned char>(c)))
                return false;
        }
        return !str.empty();
    }
    static bool ProtectMemory(void* address, size_t size, DWORD newProtection, DWORD* oldProtection)
    {
        if (address == nullptr || size == 0 || oldProtection == nullptr) return false;
        return VirtualProtect(address, size, newProtection, oldProtection) != FALSE;
    }
    static bool SafeWriteWithFallback(void* dst, const void* src, size_t size) {
        if (dst == nullptr || src == nullptr || size == 0 || size > kMaxSafeTransferSize) {
            return false;
        }
        // 热路径内存绝大多数本身可写，先 SEH 直写，避免频繁 VirtualProtect 系统调用。
        if (SafeMemcpy(dst, src, size)) {
            return true;
        }
        MEMORY_BASIC_INFORMATION mbi{};
        DWORD desiredProtect = PAGE_READWRITE;
        if (VirtualQuery(dst, &mbi, sizeof(mbi)) == sizeof(mbi) &&
            IsExecutableProtection(mbi.Protect)) {
            desiredProtect = PAGE_EXECUTE_READWRITE;
        }
        DWORD oldProtection = 0;
        if (!ProtectMemory(dst, size, desiredProtect, &oldProtection)) {
            return false;
        }
        const bool ok = SafeMemcpy(dst, src, size);
        ProtectMemory(dst, size, oldProtection, &oldProtection);
        return ok;
    }
    static bool SafeMemsetWithFallback(void* dst, int value, size_t size) {
        if (dst == nullptr || size == 0 || size > kMaxSafeTransferSize) {
            return false;
        }
        if (SafeMemset(dst, value, size)) {
            return true;
        }
        MEMORY_BASIC_INFORMATION mbi{};
        DWORD desiredProtect = PAGE_READWRITE;
        if (VirtualQuery(dst, &mbi, sizeof(mbi)) == sizeof(mbi) &&
            IsExecutableProtection(mbi.Protect)) {
            desiredProtect = PAGE_EXECUTE_READWRITE;
        }
        DWORD oldProtection = 0;
        if (!ProtectMemory(dst, size, desiredProtect, &oldProtection)) {
            return false;
        }
        const bool ok = SafeMemset(dst, value, size);
        ProtectMemory(dst, size, oldProtection, &oldProtection);
        return ok;
    }

    public:
    template<typename Ret = void, typename... Args>
    static Ret Call(uintptr_t addr, Args... args) {
        using Fn = Ret(__fastcall*)(Args...);
        auto fn = reinterpret_cast<Fn>(addr);
        return fn(std::forward<Args>(args)...);
    }

    template<typename Int>
    static std::vector<uint8_t> ToBytes(Int value, size_t size = sizeof(Int)) {
        static_assert(std::is_integral_v<Int>);

        std::vector<uint8_t> bytes;
        bytes.reserve(size);

        for (size_t i = 0; i < size; ++i) {
            bytes.push_back(static_cast<uint8_t>((static_cast<uint64_t>(value) >> (8 * i)) & 0xFF));
        }
        return bytes;
    }

    template<typename T>
    static T Read(uintptr_t targetAddress) {
        static_assert(std::is_trivially_copyable_v<T>,
                      "Read<T>: T must be trivially copyable");

        T buffer{};
        if (targetAddress == 0 || !SafeMemcpy(&buffer, reinterpret_cast<const void*>(targetAddress), sizeof(T))) {
            return T{};
        }
        return buffer;
    }
    template<typename T>
    static T Read(uintptr_t targetAddress, size_t size) {
        if (targetAddress == 0 || size == 0 || size > kMaxSafeTransferSize) {
            return {};
        }
        std::vector<uint8_t> buffer(size);
        if (!SafeMemcpy(buffer.data(), reinterpret_cast<const void*>(targetAddress), size)) {
            return {};
        }

        if constexpr (std::is_same_v<T, std::string>) {
            return BytesToHexString(buffer.data(), size, true);
        }
        else if constexpr (std::is_same_v<T, std::wstring>) {
            return BytesToHexWString(buffer.data(), size, true);
        }
        else if constexpr (std::is_same_v<T, std::vector<uint8_t>>) {
            return buffer;
        }
        else {
            static_assert(false, "Unsupported T for Read(uintptr_t targetAddress, size_t size)");
        }
    }

    // 新增：专门读取指定长度字节并返回std::vector<uint8_t>的接口
    static std::vector<uint8_t> ReadBytes(uintptr_t targetAddress, size_t readLength) {
        if (targetAddress == 0 || readLength == 0 || readLength > kMaxSafeTransferSize) {
            return std::vector<uint8_t>{};
        }
        std::vector<uint8_t> result(readLength, 0);
        if (!SafeMemcpy(result.data(), reinterpret_cast<const void*>(targetAddress), readLength)) {
            return std::vector<uint8_t>{}; // 拷贝失败返回空vector
        }
        return result;
    }

    // 基础接口：读取单个字节（无字节序问题，单字节无需转换）
    static uint8_t ReadByte(uintptr_t targetAddress) {
        uint8_t byte = 0;
        if (targetAddress != 0) {
            SafeMemcpy(&byte, reinterpret_cast<const void*>(targetAddress), sizeof(uint8_t));
        }
        return byte;
    }
    // 接口1：读取uint16_t类型（2字节），返回大端序转换后的值
    static uint16_t ReadUint16BigEndian(uintptr_t targetAddress) {
        uint8_t buf[2]{};
        if (targetAddress == 0 || !SafeMemcpy(buf, reinterpret_cast<const void*>(targetAddress), sizeof(buf))) {
            return 0;
        }
        return static_cast<uint16_t>((static_cast<uint16_t>(buf[0]) << 8) | buf[1]);
    }

    // 接口2：读取uint32_t类型（4字节），返回大端序转换后的值
    static uint32_t ReadUint32BigEndian(uintptr_t targetAddress) {
        uint8_t buf[4]{};
        if (targetAddress == 0 || !SafeMemcpy(buf, reinterpret_cast<const void*>(targetAddress), sizeof(buf))) {
            return 0;
        }
        return (static_cast<uint32_t>(buf[0]) << 24) |
               (static_cast<uint32_t>(buf[1]) << 16) |
               (static_cast<uint32_t>(buf[2]) << 8) |
               static_cast<uint32_t>(buf[3]);
    }

    // 接口3：读取uint64_t类型（8字节），返回大端序转换后的值
    static uint64_t ReadUint64BigEndian(uintptr_t targetAddress) {
        uint8_t buf[8]{};
        if (targetAddress == 0 || !SafeMemcpy(buf, reinterpret_cast<const void*>(targetAddress), sizeof(buf))) {
            return 0;
        }
        return (static_cast<uint64_t>(buf[0]) << 56) |
               (static_cast<uint64_t>(buf[1]) << 48) |
               (static_cast<uint64_t>(buf[2]) << 40) |
               (static_cast<uint64_t>(buf[3]) << 32) |
               (static_cast<uint64_t>(buf[4]) << 24) |
               (static_cast<uint64_t>(buf[5]) << 16) |
               (static_cast<uint64_t>(buf[6]) << 8) |
               static_cast<uint64_t>(buf[7]);
    }

    // 直接写入原始连续内存（无需构造临时 std::vector）
    static bool WriteRaw(uintptr_t targetAddress, const void* data, size_t size) {
        if (size == 0) return targetAddress != 0;
        return SafeWriteWithFallback(reinterpret_cast<void*>(targetAddress), data, size);
    }

    // 1. 基础类型
    template<typename T>
    static std::enable_if_t<std::is_trivially_copyable_v<T>, bool>
        Write(uintptr_t targetAddress, const T& value) {
        return SafeWriteWithFallback(reinterpret_cast<void*>(targetAddress), &value, sizeof(T));
    }

    // 2. 向量
    template<typename T>
    static bool Write(uintptr_t targetAddress, const std::vector<T>& value, size_t size = 0) {
        static_assert(std::is_trivially_copyable_v<T>,
                      "Write<T>: T must be trivially copyable");

        if (targetAddress == 0) return false;
        const uint8_t* ptr = reinterpret_cast<const uint8_t*>(value.data());
        const size_t totalSize = value.size() * sizeof(T);

        const size_t writeSize = (size > 0) ? size : totalSize;
        if (writeSize == 0) {
            return true;
        }
        if (writeSize > kMaxSafeTransferSize) {
            return false;
        }

        const size_t bytesToCopy = (size > 0 && totalSize < size) ? totalSize : writeSize;
        if (bytesToCopy > 0 && !SafeWriteWithFallback(reinterpret_cast<void*>(targetAddress), ptr, bytesToCopy)) {
            return false;
        }
        if (size > 0 && size > totalSize) {
            return SafeMemsetWithFallback(
                reinterpret_cast<uint8_t*>(targetAddress) + totalSize,
                0x00,
                size - totalSize);
        }
        return true;
    }

    // 3. 字符串
    static bool Write(uintptr_t targetAddress, const std::string& value) {
        if (targetAddress == 0) return false;
        std::vector<uint8_t> bytes_to_write;
        const void* writeData = nullptr;
        size_t writeSize = 0;

        if (IsHexString(value)) {
            bytes_to_write = HexStringToBytes(value);
            if (bytes_to_write.empty()) {
                return false;
            }

            writeData = bytes_to_write.data();
            writeSize = bytes_to_write.size();
        } else {
            writeData = value.data();
            writeSize = value.size();
        }

        if (writeSize == 0) {
            return true;
        }

        return SafeWriteWithFallback(reinterpret_cast<void*>(targetAddress), writeData, writeSize);
    }

    template<typename... Args>
    static std::vector<uint8_t> Shell(Args&&... args) {
        std::vector<uint8_t> result;

        auto append = [&](auto&& item) {
            using T = std::decay_t<decltype(item)>;

            // 单字节
            if constexpr (std::is_same_v<T, uint8_t> || std::is_same_v<T, char>) {
                result.push_back(static_cast<uint8_t>(item));
            }
            // 整数
            else if constexpr (std::is_integral_v<T>) {
                auto bytes = ToBytes(item);
                result.insert(result.end(), bytes.begin(), bytes.end());
            }
            // 字符串
            else if constexpr (std::is_same_v<T, const char*>) {
                bool isDigits = std::all_of(item, item + std::strlen(item), ::isdigit);
                if (isDigits) {
                    auto val = static_cast<int>(std::stoll(item));
                    auto bytes = ToBytes(val, sizeof(int));
                    result.insert(result.end(), bytes.begin(), bytes.end());
                } else {
                    result.insert(result.end(), item, item + std::strlen(item));
                }
            } else {
                static_assert(sizeof(T) == 0, "Unsupported type in Shell()");
            }
        };

        (append(std::forward<Args>(args)), ...);
        return result;
    }
};

inline std::ostream& operator<<(std::ostream& os, const std::vector<uint8_t>& data) {
    for (auto b : data) {
        os << std::uppercase << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(b) << " ";
    }
    return os;
}

#endif
