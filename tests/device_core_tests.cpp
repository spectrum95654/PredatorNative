#include "controls/devices/core/device_core.hpp"

#include <stdexcept>
#include <string>
#include <vector>

using namespace devices_core;

namespace {
void check(bool value) {
    if (!value)
        throw std::runtime_error("Device core test failed");
}

DeviceRecord record(const wchar_t *id, const wchar_t *name, Category category = Category::Usb) {
    DeviceRecord value;
    value.category = category;
    value.key = id;
    value.title = name;
    value.transport = Transport::Usb;
    value.state = State::Connected;
    return value;
}
} // namespace

int main() {
    Registry registry;
    auto diff = registry.replace({record(L"USB\\VID_1234&PID_5678", L"USB device"),
                                  record(L"COM3", L"Serial adapter", Category::Serial)});
    check(diff.added == 2 && diff.removed == 0 && diff.updated == 0);
    check(registry.records().size() == 2);
    check(registry.find(Category::Usb, L"usb\\vid_1234&pid_5678") != nullptr);

    diff = registry.replace({record(L"usb\\vid_1234&pid_5678", L"USB device"),
                             record(L"COM3", L"Serial adapter", Category::Serial)});
    check(!diff.changed()); // Case-only identity changes are not device changes.

    auto changed = record(L"USB\\VID_1234&PID_5678", L"USB device");
    changed.detail = L"USB 3.x";
    changed.location = L"Port_#0002.Hub_#0001";
    diff = registry.replace({changed, record(L"COM3", L"Serial adapter", Category::Serial)});
    check(diff.updated == 1 && diff.added == 0 && diff.removed == 0);

    auto duplicate_a = record(L"USB\\VID_A", L"Composite USB");
    auto duplicate_b = record(L"usb\\vid_a", L"Composite USB");
    duplicate_b.manufacturer = L"Example vendor";
    duplicate_b.container_id = L"{12345678-1234-1234-1234-123456789ABC}";
    diff = registry.replace({duplicate_a, duplicate_b});
    check(diff.added == 1 && registry.records().size() == 1);
    check(registry.records().front().manufacturer == L"Example vendor");
    check(!registry.records().front().container_id.empty());

    diff = registry.replace({});
    check(diff.removed == 1 && registry.records().empty());
    return 0;
}
