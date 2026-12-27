#include "controls/controls_panel.hpp"

namespace controls_panel {

BrightnessTarget discover_brightness() {
    BrightnessTarget target;
    using namespace predator;
    const auto items = wmi::query(
        wmi::Lane::Display, wmi::Namespace::Wmi,
        L"SELECT CurrentBrightness, InstanceName, Level FROM WmiMonitorBrightness WHERE Active=TRUE");
    if (items.size() != 1)
        return {};
    const auto value = items.front().number(L"CurrentBrightness");
    if (value > 100)
        return {};
    target.current = static_cast<int>(value);
    target.instance = items.front().text(L"InstanceName");
    if (const auto *levels = items.front().bytes(L"Level"); levels && levels->size() <= 256)
        for (const auto n : *levels)
            if (n <= 100)
                target.levels.push_back(n);
    const auto methods = wmi::query(wmi::Lane::Display, wmi::Namespace::Wmi,
                                    L"SELECT * FROM WmiMonitorBrightnessMethods WHERE Active=TRUE");
    for (const auto &item : methods)
        if (item.text(L"InstanceName") == target.instance) {
            target.path = item.text(L"__PATH");
            if (!target.path.empty())
                return target;
        }
    return {};
}

int write_brightness(const BrightnessTarget &target, unsigned requested) {
    if (target.path.empty() || requested > 100)
        return -1;
    unsigned value = requested;
    int distance = 101;
    for (auto n : target.levels) {
        int d = std::abs(int(n) - int(requested));
        if (d < distance) {
            value = n;
            distance = d;
        }
    }
    const auto out = predator::wmi::invoke(
        predator::wmi::Lane::Display, predator::wmi::Namespace::Wmi, L"WmiMonitorBrightnessMethods",
        target.path, L"WmiSetBrightness",
        {{L"Timeout", uint64_t{0}}, {L"Brightness", static_cast<uint64_t>(value)}},
        predator::wmi::Access::Write);
    if (!out) {
        OutputDebugStringW(L"WmiSetBrightness: missing output\n");
        return -1;
    }
    auto status = out->number(L"ReturnValue");
    if (status != 0) {
        auto message = L"WmiSetBrightness ReturnValue: " + std::to_wstring(status) + L"\n";
        OutputDebugStringW(message.c_str());
        return -1;
    }
    return static_cast<int>(value);
}
}
