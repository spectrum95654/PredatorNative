#include "predator/usb.hpp"
#include "predator/wmi.hpp"
#include "predator/platform.hpp"
#include <stdexcept>
namespace predator {namespace {UsbCharge read(Wmi& w){return decode_usb(w.acer_call(L"APGeAction",L"GetFunction",4,false,L"uiOutput"));}}
UsbCharge read_usb_charge(){OperationLock l;require_supported_machine();Wmi w(L"ROOT\\WMI");return read(w);}
void set_usb_charge(UsbCharge s){
if(!s.enabled)s.cutoff=30;auto cmd=usb_command(s);OperationLock l;require_supported_machine();require_isolated();require_ac50();Wmi w(L"ROOT\\WMI");auto old=read(w);if(old.enabled==s.enabled&&old.cutoff==s.cutoff)return;require_isolated();require_ac50();w.acer_call(L"APGeAction",L"SetFunction",cmd,true,L"uiOutput");Sleep(1000);auto now=read(w);if(now.enabled!=s.enabled||now.cutoff!=s.cutoff)throw std::runtime_error("USB readback mismatch");}}
