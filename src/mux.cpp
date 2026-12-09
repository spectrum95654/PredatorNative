#include "predator/mux.hpp"
#include "predator/graphics.hpp"
#include "predator/platform.hpp"
#include "predator/wmi.hpp"
#include <stdexcept>
namespace predator {namespace {MuxState read(Wmi& w){auto c=w.acer_call(L"AcerGamingFunction",L"GetGamingMiscSetting",9);auto m=w.acer_call(L"AcerGamingFunction",L"GetGamingMiscSetting",2);return {decode_mux(m),static_cast<unsigned>((c>>8)&255)};}}
MuxState read_mux(){OperationLock l;require_supported_machine();Wmi w(L"ROOT\\WMI");return read(w);}
void set_mux(MuxMode m){auto cmd=mux_command(m);OperationLock l;require_supported_machine();require_isolated();require_ac50();Wmi w(L"ROOT\\WMI");auto s=read(w);if(s.capabilities!=7)throw std::runtime_error("Unexpected MUX capabilities");if(s.configured==m)return;if(m==MuxMode::Nvidia && !nvidia_available_for_mux())throw std::runtime_error("NVIDIA unavailable");require_isolated();require_ac50();w.acer_call(L"AcerGamingFunction",L"SetGamingMiscSetting",cmd,true);for(int i=0;i<2;++i){Sleep(2000);require_isolated();require_ac50();if(read(w).configured!=m)throw std::runtime_error("MUX readback mismatch; inspect before reboot");}}
}
