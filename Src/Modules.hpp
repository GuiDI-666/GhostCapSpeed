#ifndef __MODULES_H__
#define __MODULES_H__

class Modules : public CSingleton<Modules>
{
    friend class CSingleton<Modules>;
    private:
    std::vector<HMODULE> s_modules;
    std::array<std::atomic<uintptr_t>, 4> s_fastBases{};

    public:
    void Install(const std::vector<std::wstring>& moduleNames,
                 const std::atomic<bool>* running = nullptr) {
        s_modules.clear();
        s_modules.reserve(moduleNames.size());
        for (auto& base : s_fastBases) {
            base.store(0, std::memory_order_relaxed);
        }

        for (size_t i = 0; i < moduleNames.size(); ++i) {
            HMODULE hMod = nullptr;
            while (!hMod) {
                if (running && !running->load(std::memory_order_acquire)) {
                    return;
                }
                hMod = GetModuleHandleW(moduleNames[i].c_str());
                if (hMod) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
            }
            s_modules.push_back(hMod);
            if (i < s_fastBases.size()) {
                s_fastBases[i].store(reinterpret_cast<uintptr_t>(hMod),
                                   std::memory_order_release);
            }
        }
    }

    HMODULE GetModule(uint32_t index) {
        if (index >= s_modules.size()) return nullptr;
        return s_modules[index];
    }

    uintptr_t GetModuleBase(uint32_t index) const noexcept {
        if (index >= s_fastBases.size()) return 0;
        return s_fastBases[index].load(std::memory_order_acquire);
    }
};

#endif