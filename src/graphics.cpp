#include "predator/graphics.hpp"
#include "predator/wmi.hpp"

namespace predator {
bool nvidia_available_for_mux() {
    Wmi sys(L"ROOT\\CIMV2");
    unsigned count = 0;
    for (auto &o :
         sys.query(L"SELECT PNPDeviceID, Status, ConfigManagerErrorCode FROM Win32_VideoController")) {
        if (wmi_text(o.Get(), L"PNPDeviceID").find(L"PCI\\VEN_10DE&DEV_") == 0 &&
            wmi_text(o.Get(), L"Status") == L"OK" && wmi_number(o.Get(), L"ConfigManagerErrorCode") == 0)
            ++count;
    }
    return count == 1;
}
}
