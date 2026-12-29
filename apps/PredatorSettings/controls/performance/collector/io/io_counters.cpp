#include "../../performance_popup.hpp"

namespace performance_popup {

void Collector::network(Snapshot &s) {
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

void Collector::disk(Snapshot &s) {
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
} // namespace performance_popup
