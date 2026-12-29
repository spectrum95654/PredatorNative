#pragma once
#include "turbo_oc_logic.hpp"
#include <condition_variable>
#include <mutex>
#include <thread>

namespace turbo_oc {
// Componente del proceso residente. NVML solo se usa desde su propio hilo.
class Resident {
    std::mutex mutex;
    std::condition_variable wake;
    std::thread worker;
    std::function<void(Result)> report;
    std::optional<bool> enabled, turbo;
    unsigned generation = 0;
    bool stopping = false;

    void run() noexcept;
    void signal();

public:
    ~Resident();
    void start(std::function<void(Result)> failed);
    void enable(bool on);
    void profile(bool is_turbo);
    void stop() noexcept; // quita el OC si lo había puesto
};
} // namespace turbo_oc
