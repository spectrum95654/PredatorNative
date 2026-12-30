#include "hotkeys/host/hotkeys_host.hpp"
#include "predator/wmi/wmi.hpp"
#include "../../common/task_scheduler.hpp"
#include <stdexcept>
#include <string>

namespace hotkeys_host {
namespace {
std::wstring executable() {
    std::wstring p(32768, L'\0');
    const DWORD n = GetModuleFileNameW(nullptr, p.data(), static_cast<DWORD>(p.size()));
    if (!n || n >= p.size())
        throw std::runtime_error("Path");
    p.resize(n);
    return p;
}
}

bool startup_enabled() {
    predator::wmi::ComApartment com; // Task Scheduler
    return native_tasks::enabled(native_tasks::Kind::Hotkeys);
}

void startup_enabled(bool enabled) {
    predator::wmi::ComApartment com; // Task Scheduler
    native_tasks::configure(native_tasks::Kind::Hotkeys, enabled, executable());
}
}
