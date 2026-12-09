#include "predator/display.hpp"
#include "predator/config_protocol.hpp"
#include "predator/wmi.hpp"
#include "predator/platform.hpp"
#include <stdexcept>
namespace predator {namespace {bool read(Wmi& w){return decode_overdrive(w.acer_call(L"AcerGamingFunction",L"GetGamingProfile",0));}}
bool read_overdrive(){OperationLock l;require_supported_machine();Wmi w(L"ROOT\\WMI");return read(w);}
void set_overdrive(bool b){
OperationLock l;require_supported_machine();require_isolated();require_ac50();Wmi w(L"ROOT\\WMI");if(read(w)==b)return;require_isolated();require_ac50();w.acer_call(L"AcerGamingFunction",L"SetGamingProfile",overdrive_command(b),true);Sleep(1000);if(read(w)!=b)throw std::runtime_error("Overdrive readback mismatch");}}
