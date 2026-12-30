#pragma once
// Floating "Rendimiento" window. Reads only while it is open: the popup is dismissed
// when the app loses the foreground, and closing it stops the timer and the worker.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include "collector/gpu/gpu_model.hpp"
#include "collector/gpu/gpu_telemetry.hpp"
#include "ui/dark_ui.hpp"
#include "predator/power/sensors.hpp"
#include "predator/wmi/wmi.hpp"
#include <GDIPopup.hpp>
#include <GDIPredator.hpp>
#include <pdh.h>
#include <pdhmsg.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <algorithm>
#include <atomic>
#include <map>
#include <string>
#include <vector>

namespace performance_popup {
struct Process {
    std::wstring name;
    double cpu = 0;
    std::uint64_t ram = 0;
};

struct Snapshot {
    std::optional<unsigned> cpu;
    std::vector<unsigned> cores; // P-Cores first
    unsigned p_cores = 0;
    std::uint64_t ram_used = 0, ram_total = 0;
    predator::Sensors sensors;
    gpu_telemetry::Sample gpu;
    std::vector<Process> top_cpu, top_ram;
    std::optional<std::uint64_t> received, sent, read, written; // bytes per second
};

// Keeps the previous counters; used by one worker job at a time.
class Collector {
    struct CpuTimes {
        LARGE_INTEGER idle, kernel, user, dpc, interrupt;
        ULONG interrupts;
    };
    std::vector<unsigned> order_;
    unsigned p_cores_ = 0;
    std::vector<CpuTimes> cores_;
    std::map<DWORD, std::uint64_t> times_;
    std::vector<Process> top_cpu_, top_ram_;
    ULONGLONG process_tick_ = 0, net_tick_ = 0;
    std::uint64_t received_ = 0, sent_ = 0;
    PDH_HQUERY query_ = nullptr;
    PDH_HCOUNTER read_ = nullptr, write_ = nullptr;
    gpu_telemetry::Meter gpu_;

    static std::uint64_t ticks(const FILETIME &f);

    void topology();

    void processor(Snapshot &s);

    // Top three by CPU and by RAM, instances of the same executable added together. Every 4 s.
    // RAM is ready on the first pass; CPU needs the second one.
    void processes(const std::atomic<bool> &active);

    void network(Snapshot &s);

    void disk(Snapshot &s);

public:
    Collector() = default;
    Collector(const Collector &) = delete;
    Collector &operator=(const Collector &) = delete;
    ~Collector();

    Snapshot read(const std::atomic<bool> &active);
};

struct Panel {
    static constexpr UINT_PTR timer = 0x5046;
    static constexpr UINT sample_message = WM_APP + 0x3A1;
    HFONT font;
    HWND window = nullptr;
    std::atomic<bool> active{false};
    predator::wmi::Task worker;
    Collector collector;
    Snapshot shot, next;

    void request();

    static bool init(HWND h, RECT, unsigned, void *p) noexcept;

    static void destroy(HWND h, void *p) noexcept;

    static bool message(HWND h, UINT m, WPARAM w, LPARAM, LRESULT &out, void *p) noexcept;

    static std::wstring format(const wchar_t *pattern, double value);

    static void paint(HDC dc, RECT r, unsigned dpi, const gdi_engine::Theme &t, void *p) noexcept;
};

void show(HWND anchor, HFONT font);
}
