#pragma once
// Floating "Rendimiento" window. Reads only while it is open: the popup is dismissed
// when the app loses the foreground, and closing it stops the timer and the worker.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include "controls/gpu_model.hpp"
#include "controls/gpu_telemetry.hpp"
#include "dark_ui.hpp"
#include "predator/sensors.hpp"
#include "predator/wmi.hpp"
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

    static std::uint64_t ticks(const FILETIME &f) {
        return (std::uint64_t(f.dwHighDateTime) << 32) | f.dwLowDateTime;
    }

    void topology() {
        SYSTEM_INFO info{};
        GetSystemInfo(&info);
        std::vector<BYTE> classes(info.dwNumberOfProcessors, 0);
        DWORD size = 0;
        GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &size);
        std::vector<BYTE> data(size);
        if (size && GetLogicalProcessorInformationEx(
                        RelationProcessorCore,
                        reinterpret_cast<SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *>(data.data()), &size))
            for (DWORD offset = 0; offset < size;) {
                auto *p = reinterpret_cast<SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *>(data.data() + offset);
                if (!p->Size)
                    break;
                const auto mask = p->Processor.GroupMask[0];
                if (mask.Group == 0)
                    for (unsigned i = 0; i < classes.size() && i < 64; ++i)
                        if (mask.Mask & (KAFFINITY(1) << i))
                            classes[i] = p->Processor.EfficiencyClass;
                offset += p->Size;
            }
        const BYTE top = classes.empty() ? BYTE(0) : *std::max_element(classes.begin(), classes.end());
        for (unsigned i = 0; i < classes.size(); ++i)
            if (classes[i] == top)
                order_.push_back(i);
        p_cores_ = static_cast<unsigned>(order_.size());
        for (unsigned i = 0; i < classes.size(); ++i)
            if (classes[i] != top)
                order_.push_back(i);
    }

    void processor(Snapshot &s) {
        using Query = LONG(WINAPI *)(ULONG, void *, ULONG, ULONG *);
        const auto query = reinterpret_cast<Query>(reinterpret_cast<void *>(
            GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQuerySystemInformation")));
        std::vector<CpuTimes> now(order_.size());
        ULONG used = 0;
        // 8: SystemProcessorPerformanceInformation.
        if (!query || now.empty() ||
            query(8, now.data(), static_cast<ULONG>(now.size() * sizeof(CpuTimes)), &used) < 0)
            return;
        if (cores_.size() == now.size()) {
            double total = 0;
            for (unsigned i : order_) {
                const auto all = (now[i].kernel.QuadPart - cores_[i].kernel.QuadPart) +
                                 (now[i].user.QuadPart - cores_[i].user.QuadPart);
                const auto idle = now[i].idle.QuadPart - cores_[i].idle.QuadPart;
                const double use = all > 0 ? (std::clamp)(100.0 * double(all - idle) / double(all), 0.0, 100.0) : 0;
                s.cores.push_back(static_cast<unsigned>(use + 0.5));
                total += use;
            }
            s.p_cores = p_cores_;
            s.cpu = static_cast<unsigned>(total / double(order_.size()) + 0.5);
        }
        cores_ = std::move(now);
    }

    // Top three by CPU and by RAM, instances of the same executable added together. Every 4 s.
    // RAM is ready on the first pass; CPU needs the second one.
    void processes(const std::atomic<bool> &active) {
        const auto now = GetTickCount64();
        if (process_tick_ && !top_cpu_.empty() && now - process_tick_ < 3900)
            return;
        const HANDLE list = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (list == INVALID_HANDLE_VALUE)
            return;
        std::map<DWORD, std::uint64_t> current;
        std::map<std::wstring, Process> names;
        const double wall = double(now - process_tick_) * 10000.0 * double(order_.empty() ? 1 : order_.size());
        PROCESSENTRY32W e{};
        e.dwSize = sizeof(e);
        for (BOOL more = Process32FirstW(list, &e); more && active; more = Process32NextW(list, &e)) {
            if (!e.th32ProcessID)
                continue;
            const HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, e.th32ProcessID);
            if (!p)
                continue;
            FILETIME created{}, exited{}, kernel{}, user{};
            if (GetProcessTimes(p, &created, &exited, &kernel, &user)) {
                const auto time = ticks(kernel) + ticks(user);
                current[e.th32ProcessID] = time;
                auto &row = names[e.szExeFile];
                row.name = e.szExeFile;
                PROCESS_MEMORY_COUNTERS memory{};
                if (GetProcessMemoryInfo(p, &memory, sizeof(memory)))
                    row.ram += memory.WorkingSetSize;
                const auto old = times_.find(e.th32ProcessID);
                if (process_tick_ && wall > 0 && old != times_.end() && time >= old->second)
                    row.cpu += 100.0 * double(time - old->second) / wall;
            }
            CloseHandle(p);
        }
        CloseHandle(list);
        std::vector<Process> rows;
        for (auto &row : names)
            rows.push_back(row.second);
        const size_t count = (std::min)(rows.size(), size_t(3));
        std::partial_sort(rows.begin(), rows.begin() + count, rows.end(),
                          [](const Process &a, const Process &b) { return a.ram > b.ram; });
        top_ram_.assign(rows.begin(), rows.begin() + count);
        if (process_tick_) {
            std::partial_sort(rows.begin(), rows.begin() + count, rows.end(), [](const Process &a, const Process &b) {
                return a.cpu != b.cpu ? a.cpu > b.cpu : a.ram > b.ram;
            });
            top_cpu_.assign(rows.begin(), rows.begin() + count);
        }
        times_ = std::move(current);
        process_tick_ = now;
    }

    void network(Snapshot &s) {
        PMIB_IF_TABLE2 table = nullptr;
        if (GetIfTable2(&table) != NO_ERROR)
            return;
        std::uint64_t in = 0, out = 0;
        for (ULONG i = 0; i < table->NumEntries; ++i) {
            const auto &row = table->Table[i];
            if (row.OperStatus == IfOperStatusUp && row.InterfaceAndOperStatusFlags.HardwareInterface &&
                (row.Type == 6 || row.Type == 71)) { // Ethernet, Wi-Fi
                in += row.InOctets;
                out += row.OutOctets;
            }
        }
        FreeMibTable(table);
        const auto now = GetTickCount64();
        if (net_tick_ && now > net_tick_ && in >= received_ && out >= sent_) {
            s.received = (in - received_) * 1000 / (now - net_tick_);
            s.sent = (out - sent_) * 1000 / (now - net_tick_);
        }
        received_ = in;
        sent_ = out;
        net_tick_ = now;
    }

    void disk(Snapshot &s) {
        if (!query_) {
            if (PdhOpenQueryW(nullptr, 0, &query_) != ERROR_SUCCESS)
                return;
            PdhAddEnglishCounterW(query_, L"\\PhysicalDisk(_Total)\\Disk Read Bytes/sec", 0, &read_);
            PdhAddEnglishCounterW(query_, L"\\PhysicalDisk(_Total)\\Disk Write Bytes/sec", 0, &write_);
        }
        if (PdhCollectQueryData(query_) != ERROR_SUCCESS)
            return;
        auto value = [](PDH_HCOUNTER c) -> std::optional<std::uint64_t> {
            PDH_FMT_COUNTERVALUE v{};
            if (!c || PdhGetFormattedCounterValue(c, PDH_FMT_LARGE, nullptr, &v) != ERROR_SUCCESS ||
                v.largeValue < 0)
                return {};
            return static_cast<std::uint64_t>(v.largeValue);
        };
        s.read = value(read_);
        s.written = value(write_);
    }

public:
    Collector() = default;
    Collector(const Collector &) = delete;
    Collector &operator=(const Collector &) = delete;
    ~Collector() {
        if (query_)
            PdhCloseQuery(query_);
    }

    Snapshot read(const std::atomic<bool> &active) {
        Snapshot s;
        if (order_.empty())
            topology();
        processor(s);
        MEMORYSTATUSEX memory{};
        memory.dwLength = sizeof(memory);
        if (GlobalMemoryStatusEx(&memory)) {
            s.ram_total = memory.ullTotalPhys;
            s.ram_used = memory.ullTotalPhys - memory.ullAvailPhys;
        }
        network(s);
        disk(s);
        if (active)
            processes(active);
        s.top_cpu = top_cpu_;
        s.top_ram = top_ram_;
        if (active) {
            try {
                s.gpu = gpu_.Read();
            } catch (...) {}
        }
        if (active) {
            try {
                s.sensors = predator::read_temperatures(true, &active);
            } catch (...) {}
        }
        return s;
    }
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

    void request() {
        if (!active || worker.joinable())
            return;
        const HWND target = window;
        try {
            worker = predator::wmi::post(predator::wmi::TaskQueue::Telemetry, [this, target] {
                try {
                    next = collector.read(active);
                } catch (...) {
                    next = {};
                }
                PostMessageW(target, sample_message, 0, 0);
            });
        } catch (...) {}
    }

    static bool init(HWND h, RECT, unsigned, void *p) noexcept {
        auto &s = *static_cast<Panel *>(p);
        s.window = h;
        s.active = true;
        s.request();
        // Rates need two samples: the second one comes early.
        return SetTimer(h, timer, 1000, nullptr) != 0;
    }

    static void destroy(HWND h, void *p) noexcept {
        auto &s = *static_cast<Panel *>(p);
        s.active = false;
        KillTimer(h, timer);
        s.worker.join();
    }

    static bool message(HWND h, UINT m, WPARAM w, LPARAM, LRESULT &out, void *p) noexcept {
        auto &s = *static_cast<Panel *>(p);
        if (m == WM_TIMER && w == timer) {
            SetTimer(h, timer, 2000, nullptr);
            s.request();
        } else if (m == sample_message && s.active) {
            s.worker.join();
            s.shot = std::move(s.next);
            InvalidateRect(h, nullptr, FALSE);
        } else
            return false;
        out = 0;
        return true;
    }

    static std::wstring format(const wchar_t *pattern, double value) {
        wchar_t text[48]{};
        swprintf_s(text, pattern, value);
        return text;
    }

    static void paint(HDC dc, RECT r, unsigned dpi, const gdi_engine::Theme &t, void *p) noexcept {
        using namespace gdi_engine;
        auto &s = *static_cast<Panel *>(p);
        const auto &a = s.shot;
        try {
            DrawContext c(dc, dpi, t);
            auto px = [dpi](int n) { return scale(n, dpi); };
            const int width = MulDiv(r.right - r.left, 96, static_cast<int>(dpi)), half = (width - 8) / 2;
            auto x = [&](int n) { return r.left + px(n); };
            auto y = [&](int n) { return r.top + px(n); };
            auto text = [&](int left, int top, int w, const std::wstring &value, COLORREF color,
                            UINT align = DT_LEFT) {
                c.text({x(left), y(top), x(left + w), y(top + 16)}, value.c_str(), s.font, color,
                       align | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
            };
            auto row = [&](int left, int top, int w, const std::wstring &label, const std::wstring &value) {
                text(left, top, w, label, t.muted);
                text(left, top, w, value, t.text, DT_RIGHT);
            };
            auto bar = [&](int left, int top, int w, unsigned percent) {
                fill(dc, {x(left), y(top), x(left + w), y(top + 5)}, t.border);
                fill(dc, {x(left), y(top), x(left) + MulDiv(px(w), (std::min)(percent, 100u), 100), y(top + 5)},
                     t.accent);
            };
            auto box = [&](int left, int top, int w, int h) {
                paint_rounded_frame(dc, {x(left), y(top), x(left + w), y(top + h)}, px(4), t.surface, t.surface,
                                    t.border);
            };
            auto head = [&](int left, int top, Glyph g, const wchar_t *name) {
                draw(dc, x(left + 16), y(top + 14), px(16), g, t.text, t.surface);
                text(left + 30, top + 6, 190, name, t.text);
            };
            auto temperature = [&](const auto &value) {
                return value ? std::to_wstring(*value) + L" °C" : std::wstring(L"—");
            };
            auto heat = [&](const auto &value) {
                return value && *value >= 90   ? RGB(232, 72, 72)
                       : value && *value >= 80 ? RGB(224, 150, 32)
                                               : t.text;
            };
            auto percent = [](const std::optional<unsigned> &v) {
                return v ? std::to_wstring(*v) + L" %" : std::wstring(L"—");
            };
            auto memory = [&](const std::optional<std::uint64_t> &used, const std::optional<std::uint64_t> &total) {
                if (!used || !total || !*total)
                    return std::wstring(L"—");
                return format(L"%.1f", double(*used) / 1073741824.0) + L" / " +
                       format(L"%.0f GB", double(*total) / 1073741824.0);
            };
            auto speed = [&](const std::optional<std::uint64_t> &v) {
                return v ? format(L"%.1f MB/s", double(*v) / 1e6) : std::wstring(L"—");
            };

            head(0, 0, Glyph::Activity, L"Rendimiento");

            // CPU
            box(0, 26, half, 164);
            draw_predator(dc, x(16), y(40), px(20), PredatorGlyph::PowerCpu, t.text, t.surface);
            text(30, 32, 100, L"CPU", t.text);
            text(10, 32, half - 20, temperature(a.sensors.cpu_c), heat(a.sensors.cpu_c), DT_RIGHT);
            row(10, 54, half - 20, L"Uso", percent(a.cpu));
            bar(10, 72, half - 20, a.cpu.value_or(0));
            const std::optional<std::uint64_t> used = a.ram_used, total = a.ram_total;
            row(10, 80, half - 20, L"RAM", memory(used, total));
            bar(10, 98, half - 20,
                a.ram_total ? static_cast<unsigned>(100 * a.ram_used / a.ram_total) : 0);
            if (!a.cores.empty()) {
                const auto count = static_cast<int>(a.cores.size()), efficient = count - static_cast<int>(a.p_cores);
                row(10, 108, half - 20,
                    std::to_wstring(a.p_cores) + (efficient ? L" P-Cores" : L" núcleos"),
                    efficient ? std::to_wstring(efficient) + L" E-Cores" : L"");
                for (int i = 0; i < count; ++i) {
                    const int left = 10 + i * (half - 20) / count;
                    const int w = (std::max)(2, (half - 20) / count - 2);
                    fill(dc, {x(left), y(128), x(left + w), y(178)}, t.border);
                    fill(dc, {x(left), y(178) - MulDiv(px(50), a.cores[i], 100), x(left + w), y(178)},
                         i < static_cast<int>(a.p_cores) ? t.accent : t.muted);
                }
            }

            // GPU
            const int right = half + 8;
            box(right, 26, half, 164);
            head(right, 26, Glyph::Graphics, L"GPU");
            text(right + 10, 32, half - 20, temperature(a.sensors.gpu_c), heat(a.sensors.gpu_c), DT_RIGHT);
            row(right + 10, 54, half - 20, L"Uso", percent(a.gpu.utilization));
            bar(right + 10, 72, half - 20, a.gpu.utilization.value_or(0));
            row(right + 10, 80, half - 20, L"VRAM", memory(a.gpu.used, a.gpu.total));
            bar(right + 10, 98, half - 20,
                a.gpu.used && a.gpu.total ? gpu_telemetry::memory_percent(*a.gpu.used, *a.gpu.total).value_or(0) : 0);
            row(right + 10, 108, half - 20, L"Compartida", memory(a.gpu.shared_used, a.gpu.shared_total));
            row(right + 10, 126, half - 20, L"3D", percent(a.gpu.three_d));
            row(right + 10, 144, half - 20, L"Decodificación", percent(a.gpu.decode));
            row(right + 10, 162, half - 20, L"Codificación", percent(a.gpu.encode));

            // Processes
            box(0, 196, width, 98);
            head(0, 196, Glyph::Gauge, L"Procesos que más consumen");
            const int column = half - 20;
            text(10, 222, column, L"Más CPU", t.muted);
            text(right + 10, 222, column, L"Más RAM", t.muted);
            for (size_t i = 0; i < a.top_cpu.size() && i < 3; ++i) {
                const int top = 240 + static_cast<int>(i) * 18;
                text(10, top, column - 60, a.top_cpu[i].name, t.text);
                text(10 + column - 56, top, 56, format(L"%.0f %%", a.top_cpu[i].cpu), t.text, DT_RIGHT);
            }
            for (size_t i = 0; i < a.top_ram.size() && i < 3; ++i) {
                const int top = 240 + static_cast<int>(i) * 18;
                const double bytes = double(a.top_ram[i].ram);
                text(right + 10, top, column - 70, a.top_ram[i].name, t.text);
                text(right + 10 + column - 66, top, 66,
                     bytes >= 1073741824.0 ? format(L"%.1f GB", bytes / 1073741824.0)
                                           : format(L"%.0f MB", bytes / 1048576.0),
                     t.text, DT_RIGHT);
            }
            if (a.top_cpu.empty())
                text(10, 240, column, L"Midiendo…", t.muted);

            // Network and disk
            box(0, 300, half, 66);
            head(0, 300, Glyph::Ethernet, L"Red");
            row(10, 326, half - 20, L"Bajada", speed(a.received));
            row(10, 344, half - 20, L"Subida", speed(a.sent));
            box(right, 300, half, 66);
            head(right, 300, Glyph::Drive, L"Disco");
            row(right + 10, 326, half - 20, L"Lectura", speed(a.read));
            row(right + 10, 344, half - 20, L"Escritura", speed(a.written));

            // Footer
            draw(dc, x(16), y(380), px(16), Glyph::Temperature, t.text, t.surface);
            text(30, 372, half - 30, L"Sistema " + temperature(a.sensors.auxiliary_c), t.muted);
            const auto minutes = GetTickCount64() / 60000;
            const auto uptime = minutes >= 1440 ? std::to_wstring(minutes / 1440) + L" d " +
                                                      std::to_wstring(minutes / 60 % 24) + L" h"
                                                : std::to_wstring(minutes / 60) + L" h " +
                                                      std::to_wstring(minutes % 60) + L" min";
            text(right, 372, half - 4, L"Encendido " + uptime, t.muted, DT_RIGHT);
        } catch (...) {}
    }
};

inline void show(HWND anchor, HFONT font) {
    Panel panel{font};
    gdi_engine::PopupPanelConfig config;
    config.title = L"Rendimiento";
    config.width = 580;
    config.height = 400; // 390 of content plus the 5 DIP popup inset
    config.right_align = false;
    config.prefer_above = true;
    config.context = &panel;
    config.initialize = Panel::init;
    config.destroy = Panel::destroy;
    config.paint = Panel::paint;
    config.message = Panel::message;
    gdi_engine::show_popup_panel(anchor, config);
}
}
