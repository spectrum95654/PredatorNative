#include "../../performance_popup.hpp"

namespace performance_popup {

Collector::~Collector() {
    if (query_)
        PdhCloseQuery(query_);
}

Snapshot Collector::read(const std::atomic<bool> &active) {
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
} // namespace performance_popup
