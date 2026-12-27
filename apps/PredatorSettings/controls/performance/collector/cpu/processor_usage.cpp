#include "../../performance_popup.hpp"

namespace performance_popup {

void Collector::topology() {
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

void Collector::processor(Snapshot &s) {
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
} // namespace performance_popup
