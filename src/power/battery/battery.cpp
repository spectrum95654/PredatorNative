#include "predator/power/battery.hpp"
#include "predator/core/platform.hpp"
#include "predator/wmi/acer.hpp"
#include <stdexcept>
#include <setupapi.h>
#include <winioctl.h>
#include <poclass.h>
#include <vector>

namespace predator {
BatteryLimit read_battery_limit() {
    OperationLock l;
    return acer::battery_limit();
}

void set_battery_limit(bool enabled) {
    OperationLock l;
    acer::battery_set_limit(enabled);
    Sleep(100);
    if (acer::battery_limit().limited() != enabled)
        throw std::runtime_error("Battery limit readback mismatch");
}
}

namespace predator {
void set_battery_calibration(bool enabled) {
    OperationLock l;
    const auto before = acer::battery_limit();
    if (enabled) {
        if (battery_calibration_status(before) != CalibrationStatus::Inactive)
            throw std::runtime_error("Calibration unavailable or active");
    } else if (!calibration_cancel_allowed(before))
        throw std::runtime_error("Calibration not active");
    acer::battery_set_calibration(enabled);
    Sleep(100);
    if (battery_calibration_status(acer::battery_limit()) !=
        (enabled ? CalibrationStatus::Active : CalibrationStatus::Inactive))
        throw std::runtime_error("Calibration readback mismatch");
}
}

namespace predator {
BatteryHealth read_battery_health() {
    OperationLock l;
    BatteryHealth result;
    auto stat = wmi::query(
        wmi::Lane::Platform, wmi::Namespace::Wmi,
        L"SELECT InstanceName, DesignedCapacity FROM BatteryStaticData WHERE Active = TRUE");
    if (stat.size() != 1)
        return result;
    try {
        auto full = wmi::query(
            wmi::Lane::Platform, wmi::Namespace::Wmi,
            L"SELECT InstanceName, FullChargedCapacity FROM BatteryFullChargedCapacity WHERE Active = TRUE");
        if (full.size() != 1 ||
            stat[0].text(L"InstanceName") != full[0].text(L"InstanceName"))
            return result;
        auto d = stat[0].number(L"DesignedCapacity"),
             f = full[0].number(L"FullChargedCapacity");
        if (!d || !f || d >= 0xffffffffULL || f >= 0xffffffffULL)
            return result;
        result.designed_mwh = d;
        result.full_mwh = f;
        result.health_percent = 100.0 * static_cast<double>(f) / static_cast<double>(d);
    } catch (const std::exception &) {}
    return result;
}
}
