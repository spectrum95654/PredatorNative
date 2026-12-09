#include "predator/power.hpp"
#include "predator/platform.hpp"
#include "predator/hid.hpp"
#include <stdexcept>
namespace predator {
PowerReading read_power(){OperationLock lock;require_supported_machine();HidCollection h;auto r=parse_ac_status(h.exchange(ac_status_request()));if(!r)throw std::runtime_error("Unexpected GetACStatus response");auto p=power_status();return {decode_ac_status(*r),*r,p.ACLineStatus,p.BatteryLifePercent,p.BatteryFlag};}
}
