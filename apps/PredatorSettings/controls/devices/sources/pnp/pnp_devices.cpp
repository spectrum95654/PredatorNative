#include "../../devices_panel.hpp"

namespace devices_panel {
namespace {

void enrich(Item &item, HDEVINFO list, SP_DEVINFO_DATA &dev, devices_core::Category category,
            devices_core::Transport transport) {
    item.category = category;
    item.transport = transport;
    item.state = devices_core::State::Connected;
    item.hardware_id = device_hardware_id(list, dev);
    item.container_id = device_container_id(list, dev);
    item.location = device_location(list, dev);
    item.service = property(list, dev, SPDRP_SERVICE);
    ULONG status = 0, problem = 0;
    if (CM_Get_DevNode_Status(&status, &problem, dev.DevInst, 0) == CR_SUCCESS && problem) {
        item.problem_code = problem;
        item.state = devices_core::State::Problem;
        item.detail += L" · Problema " + std::to_wstring(problem);
    }
}

} // namespace

void pnp(std::vector<Category> &groups) {
    PnpList list{SetupDiGetClassDevsW(nullptr, nullptr, nullptr, DIGCF_PRESENT | DIGCF_ALLCLASSES)};
    if (list.h == INVALID_HANDLE_VALUE)
        return;
    std::vector<Item> usb;
    std::vector<std::wstring> serial_ids;
    for (DWORD i = 0;; ++i) {
        SP_DEVINFO_DATA dev{sizeof(dev)};
        if (!SetupDiEnumDeviceInfo(list.h, i, &dev))
            break;
        wchar_t idbuf[1024]{};
        if (!SetupDiGetDeviceInstanceIdW(list.h, &dev, idbuf, 1024, nullptr))
            continue;
        std::wstring instance = idbuf, id = upper(instance);
        auto name = property(list.h, dev, SPDRP_FRIENDLYNAME);
        if (name.empty())
            name = property(list.h, dev, SPDRP_DEVICEDESC);
        if (name.empty())
            name = instance;
        auto reg = SetupDiOpenDevRegKey(list.h, &dev, DICS_FLAG_GLOBAL, 0, DIREG_DEV, KEY_QUERY_VALUE);
        auto port = regstr(reg, L"PortName");
        if (reg != INVALID_HANDLE_VALUE)
            RegCloseKey(reg);
        const bool serial = com_name(port);
        const bool isusb = begins(id, L"USB\\VID_") && id.find(L"&MI_") == std::wstring::npos;
        const auto service = upper(property(list.h, dev, SPDRP_SERVICE));
        if (service == L"USB4DEVICEROUTER") {
            DEVINST parent{};
            wchar_t parent_service[128]{};
            ULONG bytes = sizeof(parent_service), kind = 0;
            if (CM_Get_Parent(&parent, dev.DevInst, 0) == CR_SUCCESS &&
                CM_Get_DevNode_Registry_PropertyW(parent, CM_DRP_SERVICE, &kind, parent_service, &bytes, 0) ==
                    CR_SUCCESS &&
                kind == REG_SZ && upper(parent_service) == L"USB4DEVICEROUTER") {
                Item item{instance, name, L"Router USB4 / Thunderbolt", L"", property(list.h, dev, SPDRP_MFG),
                          driver_version(list.h, dev), instance};
                enrich(item, list.h, dev, devices_core::Category::Usb4, devices_core::Transport::Thunderbolt);
                groups[7].items.push_back(std::move(item));
            }
            continue;
        }
        // Only actual present nodes; no USB controller/root hub advertised as an attached device.
        if (!serial && !isusb)
            continue;
        Item item{instance,
                  name,
                  serial ? port : L"USB",
                  port,
                  property(list.h, dev, SPDRP_MFG),
                  driver_version(list.h, dev),
                  instance};
        if (serial) {
            item.title = port + L" · " + name;
            enrich(item, list.h, dev, devices_core::Category::Serial, devices_core::Transport::Serial);
            groups[0].items.push_back(item);
            serial_ids.push_back(id);
            DEVINST parent = dev.DevInst;
            for (int k = 0; k < 4; ++k) {
                DEVINST next{};
                if (CM_Get_Parent(&next, parent, 0) != CR_SUCCESS)
                    break;
                parent = next;
                wchar_t parentid[MAX_DEVICE_ID_LEN]{};
                if (CM_Get_Device_IDW(parent, parentid, MAX_DEVICE_ID_LEN, 0) == CR_SUCCESS)
                    serial_ids.push_back(upper(parentid));
            }
        } else {
            enrich(item, list.h, dev, devices_core::Category::Usb, devices_core::Transport::Usb);
            usb.push_back(std::move(item));
        }
    }
    for (auto &item : usb)
        if (std::find(serial_ids.begin(), serial_ids.end(), upper(item.instance)) == serial_ids.end())
            groups[1].items.push_back(std::move(item));
}
} // namespace devices_panel
