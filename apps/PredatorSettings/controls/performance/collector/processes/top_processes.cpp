#include "../../performance_popup.hpp"

namespace performance_popup {

std::uint64_t Collector::ticks(const FILETIME &f) {
    return (std::uint64_t(f.dwHighDateTime) << 32) | f.dwLowDateTime;
}

// Top three by CPU and by RAM, instances of the same executable added together. Every 4 s.
// RAM is ready on the first pass; CPU needs the second one.
void Collector::processes(const std::atomic<bool> &active) {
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
} // namespace performance_popup
