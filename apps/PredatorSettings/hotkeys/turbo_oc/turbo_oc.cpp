#include "turbo_oc.hpp"
#include <windows.h>
#include <chrono>
#include <utility>

namespace turbo_oc {
namespace {
// nvmlClockOffset_v1_t; el byte alto de `version` es la versión de la estructura.
struct ClockOffset {
    unsigned version;
    int type, pstate, offset, min, max;
};
static_assert(sizeof(ClockOffset) == 24);
constexpr unsigned offset_version = static_cast<unsigned>(sizeof(ClockOffset)) | (1u << 24);
constexpr int graphics_clock = 0, memory_clock = 2, p0 = 0;

class Nvml {
    using Plain = int (*)();
    using Handle = int (*)(unsigned, void **);
    using Offset = int (*)(void *, ClockOffset *);
    HMODULE dll = nullptr;
    Plain init{}, shutdown{};
    Handle handle{};
    Offset get{}, set{};

    template <class F> bool resolve(F &f, const char *name) {
        f = reinterpret_cast<F>(reinterpret_cast<void *>(GetProcAddress(dll, name)));
        return f != nullptr;
    }

    bool load() {
        if (!dll)
            dll = LoadLibraryExW(L"nvml.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        return dll && resolve(init, "nvmlInit_v2") && resolve(shutdown, "nvmlShutdown") &&
               resolve(handle, "nvmlDeviceGetHandleByIndex_v2") &&
               resolve(get, "nvmlDeviceGetClockOffsets") && resolve(set, "nvmlDeviceSetClockOffsets");
    }

    // Init y shutdown en cada operación: la GPU puede volver a dormirse.
    template <class F> bool session(F f) {
        if (!load() || init() != 0)
            return false;
        void *gpu = nullptr;
        const bool ok = handle(0, &gpu) == 0 && f(gpu);
        shutdown();
        return ok;
    }

public:
    ~Nvml() {
        if (dll)
            FreeLibrary(dll);
    }

    bool write(Offsets value) {
        return session([&](void *gpu) {
            ClockOffset core{offset_version, graphics_clock, p0, value.core, 0, 0};
            ClockOffset memory{offset_version, memory_clock, p0, value.memory, 0, 0};
            const bool a = set(gpu, &core) == 0;
            const bool b = set(gpu, &memory) == 0;
            return a && b;
        });
    }

    std::optional<Offsets> read() {
        Offsets value;
        const bool ok = session([&](void *gpu) {
            ClockOffset core{offset_version, graphics_clock, p0, 0, 0, 0};
            ClockOffset memory{offset_version, memory_clock, p0, 0, 0, 0};
            if (get(gpu, &core) != 0 || get(gpu, &memory) != 0)
                return false;
            value = {core.offset, memory.offset};
            return true;
        });
        return ok ? std::optional<Offsets>(value) : std::nullopt;
    }
};
} // namespace

Resident::~Resident() {
    stop();
}

void Resident::start(std::function<void(Result)> failed) {
    report = std::move(failed);
    worker = std::thread([this] { run(); });
}

void Resident::signal() {
    ++generation;
    wake.notify_all();
}

void Resident::enable(bool on) {
    std::lock_guard<std::mutex> lock(mutex);
    if (enabled != on) {
        enabled = on;
        signal();
    }
}

void Resident::profile(bool is_turbo) {
    std::lock_guard<std::mutex> lock(mutex);
    if (turbo != is_turbo) {
        turbo = is_turbo;
        signal();
    }
}

void Resident::stop() noexcept {
    try {
        {
            std::lock_guard<std::mutex> lock(mutex);
            stopping = true;
        }
        wake.notify_all();
        if (worker.joinable())
            worker.join();
    } catch (...) {}
}

void Resident::run() noexcept {
    try {
        Nvml nvml;
        Controller controller;
        unsigned seen = 0;
        Gpu gpu;
        gpu.write = [&](Offsets v) { return nvml.write(v); };
        gpu.read = [&] { return nvml.read(); };
        gpu.pause = [&] {
            std::unique_lock<std::mutex> lock(mutex);
            return !wake.wait_for(lock, std::chrono::seconds(1),
                                  [&] { return stopping || generation != seen; });
        };
        for (;;) {
            std::unique_lock<std::mutex> lock(mutex);
            wake.wait(lock, [&] { return stopping || generation != seen; });
            if (stopping)
                break;
            seen = generation;
            const bool on = enabled.value_or(false);
            const auto current = turbo;
            const bool known = enabled.has_value();
            lock.unlock();
            if (!known)
                continue;
            const auto result = controller.update(on, current, gpu);
            if (report && (result == Result::ApplyFailed || result == Result::RemoveFailed))
                report(result);
        }
        controller.release(gpu);
    } catch (...) {}
}
} // namespace turbo_oc
