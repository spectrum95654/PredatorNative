#include "predator/battery.hpp"
#include "predator/platform.hpp"
#include "predator/wmi.hpp"
#include <stdexcept>
namespace predator {BatteryLimit read_battery_limit(){OperationLock l;require_supported_machine();Wmi w(L"ROOT\\WMI");return w.battery_limit();}
void set_battery_limit(bool enabled){
OperationLock l;require_supported_machine();require_isolated();require_ac50();Wmi w(L"ROOT\\WMI");if(w.battery_limit().limited()==enabled)return;require_isolated();require_ac50();w.battery_set_limit(enabled);Sleep(1000);if(w.battery_limit().limited()!=enabled)throw std::runtime_error("Battery limit readback mismatch");}}

namespace predator {BatteryHealth read_battery_health(){OperationLock l;require_supported_machine();Wmi w(L"ROOT\\WMI");BatteryHealth result;auto stat=w.query(L"SELECT InstanceName, DesignedCapacity FROM BatteryStaticData WHERE Active = TRUE");auto full=w.query(L"SELECT InstanceName, FullChargedCapacity FROM BatteryFullChargedCapacity WHERE Active = TRUE");if(stat.size()!=1||full.size()!=1||wmi_text(stat[0].Get(),L"InstanceName")!=wmi_text(full[0].Get(),L"InstanceName"))return result;auto d=wmi_number(stat[0].Get(),L"DesignedCapacity"),f=wmi_number(full[0].Get(),L"FullChargedCapacity");if(!d||!f||d>=0xffffffffULL||f>=0xffffffffULL)return result;result.designed_mwh=d;result.full_mwh=f;result.health_percent=100.0*static_cast<double>(f)/static_cast<double>(d);return result;}}
