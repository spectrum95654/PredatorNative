#include "predator/display.hpp"
#include "predator/config_protocol.hpp"
#include "predator/wmi.hpp"
#include "predator/platform.hpp"
#include <stdexcept>
namespace predator {namespace {bool read_post(Wmi& w){return decode_post_animation(w.acer_call(L"AcerGamingFunction",L"GetGamingMiscSetting",0x06));}bool read(Wmi& w){return decode_overdrive(w.acer_call(L"AcerGamingFunction",L"GetGamingProfile",0));}}
bool read_overdrive(){OperationLock l;require_supported_machine();Wmi w(L"ROOT\\WMI");return read(w);}
void set_overdrive(bool b){
OperationLock l;require_supported_machine();require_ac50();Wmi w(L"ROOT\\WMI");if(read(w)==b)return;require_ac50();w.acer_call(L"AcerGamingFunction",L"SetGamingProfile",overdrive_command(b),true);Sleep(1000);if(read(w)!=b)throw std::runtime_error("Overdrive readback mismatch");}
bool read_post_animation(){OperationLock l;require_supported_machine();Wmi w(L"ROOT\\WMI");return read_post(w);}
void set_post_animation(bool enabled){OperationLock l;require_supported_machine();require_ac50();Wmi w(L"ROOT\\WMI");if(read_post(w)==enabled)return;require_ac50();w.acer_call(L"AcerGamingFunction",L"SetGamingMiscSetting",post_animation_command(enabled),true);if(read_post(w)!=enabled)throw std::runtime_error("POST animation readback mismatch");}
}
