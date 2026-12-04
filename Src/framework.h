#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
// 操作系统 API
#include <Windows.h>
#include <TlHelp32.h>

// 内存管理
#include <memory>

// 容器
#include <array>
#include <vector>
#include <unordered_map>
#include <unordered_set>

// 字符串与流
#include <string>
#include <sstream>
#include <fstream>
#include <filesystem>

// 算法
#include <algorithm>

// 并发与同步
#include <mutex>
#include <thread>
#include <atomic>

// 单例模版
template <typename T>
class CSingleton
{
    protected:
    CSingleton() = default;
    ~CSingleton() = default;
    CSingleton(const CSingleton&) = delete;
    CSingleton& operator=(const CSingleton&) = delete;
    CSingleton(CSingleton&&) = delete;
    CSingleton& operator=(CSingleton&&) = delete;

    private:
    struct Deleter { void operator() (T* p) const { delete p; } };
    friend struct Deleter;
    inline static std::unique_ptr<T, Deleter> s_Instance = nullptr;

    public:
    static T& GetInstance() {
        static std::once_flag m_OnceFlag;
        std::call_once(m_OnceFlag, []() {
            s_Instance = std::unique_ptr<T, Deleter>(new T(), Deleter());
                       });
        return *s_Instance;
    }
};

// 自定义
#include "Xor.hpp"
#include "Logger.hpp"
#include "Memory.hpp"
#include "Modules.hpp"
#include "Offsets.h"