#ifndef __LOGGER_H__
#define __LOGGER_H__

#include <type_traits>
#include <cstdarg>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <chrono>
#include <iomanip>
#include <mutex>
#include <sstream>
#include <ShlObj.h>

// 日志类型枚举（清晰区分 3 种日志）
enum class LogType
{
    Normal,  // 默认日志
    Type2,   // 第二种
    Type3    // 第三种
};

class Logger
{
private:
    Logger() = default;
    ~Logger() = default;
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;
    Logger(Logger&&) = delete;
    Logger& operator=(Logger&&) = delete;

    // 根据日志类型返回对应文件名
    static std::wstring GetLogFileName(LogType type)
    {
        switch (type)
        {
        case LogType::Normal: return L"GhostCapSpeed_Log.txt";
        case LogType::Type2:  return L"GhostCapSpeed_Log2.txt";
        case LogType::Type3:  return L"GhostCapSpeed_Log3.txt";
        default:              return L"GhostCapSpeed_Log.txt";
        }
    }

    // 获取桌面路径（通用）
    static std::filesystem::path GetDesktopPath()
    {
        std::filesystem::path desktopPath;
        PWSTR path = nullptr;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Desktop, 0, NULL, &path)))
        {
            desktopPath = path;
            CoTaskMemFree(path);
        }
        else
        {
            desktopPath = std::filesystem::current_path();
        }
        return desktopPath;
    }

    // 获取对应日志的完整路径
    static std::filesystem::path GetLogFilePath(LogType type)
    {
        static const std::filesystem::path desktop = GetDesktopPath();
        return desktop / GetLogFileName(type);
    }

    static std::mutex& LogMutex()
    {
        static std::mutex m;
        return m;
    }

    template<typename T>
    static std::basic_string<T> FormatString(const T* format, va_list args)
    {
        va_list args_copy;
        va_copy(args_copy, args);

        int length = 0;
        if constexpr (std::is_same_v<T, wchar_t>)
            length = _vscwprintf(format, args_copy);
        else
            length = _vscprintf(format, args_copy);

        va_end(args_copy);

        if (length <= 0) return {};

        std::unique_ptr<T[]> buffer = std::make_unique<T[]>(length + 1);
        if constexpr (std::is_same_v<T, wchar_t>)
            vswprintf_s(buffer.get(), length + 1, format, args);
        else
            vsnprintf_s(buffer.get(), length + 1, _TRUNCATE, format, args);

        return std::basic_string<T>(buffer.get());
    }

    template<typename CharT>
    static void LogInternal(LogType type, const CharT* format, va_list args)
    {
        if (!IsEnabled().load(std::memory_order_relaxed)) return;

        auto msg = FormatString(format, args);
        auto path = GetLogFilePath(type);

        // 输出到调试器
        if constexpr (std::is_same_v<CharT, wchar_t>)
        {
            OutputDebugStringW((L"[+] " + msg + L"\n").c_str());
        }
        else
        {
            OutputDebugStringA(("[+] " + msg + "\n").c_str());
        }

        // 输出到对应日志文件（加锁防止多线程写入交错，不构造 locale 开销）
        try
        {
            auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
            tm localTm{};
            localtime_s(&localTm, &now);

            std::lock_guard<std::mutex> lock(LogMutex());
            if constexpr (std::is_same_v<CharT, wchar_t>)
            {
                wchar_t timeBuf[32]{};
                wcsftime(timeBuf, sizeof(timeBuf) / sizeof(timeBuf[0]), L"[%Y-%m-%d %H:%M:%S] ", &localTm);
                std::wofstream ofs(path, std::ios::app);
                if (ofs)
                {
                    ofs << timeBuf << msg << L"\n";
                }
            }
            else
            {
                char timeBuf[32]{};
                strftime(timeBuf, sizeof(timeBuf), "[%Y-%m-%d %H:%M:%S] ", &localTm);
                std::ofstream ofs(path, std::ios::app);
                if (ofs)
                {
                    ofs << timeBuf << msg << "\n";
                }
            }
        }
        catch (...) {}
    }

public:
    static std::atomic_bool& IsEnabled()
    {
        static std::atomic_bool enabled = false;
        return enabled;
    }

    // 普通日志
    static void Out(const char* format, ...)
    {
        if (!IsEnabled().load(std::memory_order_relaxed)) return;
        va_list args;
        va_start(args, format);
        LogInternal(LogType::Normal, format, args);
        va_end(args);
    }

    // 日志2
    static void Out2(const char* format, ...)
    {
        if (!IsEnabled().load(std::memory_order_relaxed)) return;
        va_list args;
        va_start(args, format);
        LogInternal(LogType::Type2, format, args);
        va_end(args);
    }

    // 日志3
    static void Out3(const char* format, ...)
    {
        if (!IsEnabled().load(std::memory_order_relaxed)) return;
        va_list args;
        va_start(args, format);
        LogInternal(LogType::Type3, format, args);
        va_end(args);
    }

    // 宽字符版本（可选）
    static void OutW(const wchar_t* format, ...)
    {
        if (!IsEnabled().load(std::memory_order_relaxed)) return;
        va_list args;
        va_start(args, format);
        LogInternal(LogType::Normal, format, args);
        va_end(args);
    }

    static void Out2W(const wchar_t* format, ...)
    {
        if (!IsEnabled().load(std::memory_order_relaxed)) return;
        va_list args;
        va_start(args, format);
        LogInternal(LogType::Type2, format, args);
        va_end(args);
    }

    static void Out3W(const wchar_t* format, ...)
    {
        if (!IsEnabled().load(std::memory_order_relaxed)) return;
        va_list args;
        va_start(args, format);
        LogInternal(LogType::Type3, format, args);
        va_end(args);
    }
};

#endif
