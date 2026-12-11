#include "predator/fans.hpp"
#include "predator/wmi.hpp"
#include "predator/platform.hpp"
#include "predator/profiles.hpp"
#include <stdexcept>
namespace predator {
namespace {uint64_t call(Wmi& w,const wchar_t* m,uint64_t v,bool wr=false){return w.acer_call(L"AcerGamingFunction",m,v,wr);}uint16_t behavior(Wmi& w){return static_cast<uint16_t>(call(w,L"GetGamingFanBehavior",9)>>8);}
uint16_t speed(Wmi& w,unsigned channel){return static_cast<uint16_t>(call(w,L"GetGamingFanSpeed",channel)>>8);}
FansState read(Wmi& w){return {behavior(w),speed(w,1),speed(w,4)};}}
FansState read_fans(){OperationLock lock;Wmi w(L"ROOT\\WMI");return read(w);}
void set_fans(FanMode mode){OperationLock lock;require_ac50();const auto initial_profile=get_profile();Wmi w(L"ROOT\\WMI");auto current=behavior(w);if(current!=0x41&&current!=0x82&&current!=0x42&&current!=0x81&&current!=0x43&&current!=0xc1&&current!=0xc3)throw std::runtime_error("Unknown fan behavior");uint64_t cmd=0;uint16_t expected=0;switch(mode){case FanMode::Auto:cmd=0x410009;expected=0x41;break;case FanMode::MaxBoth:cmd=0x820009;expected=0x82;break;case FanMode::MaxCpu:cmd=0x020001;expected=0x42;break;case FanMode::MaxGpu:cmd=0x800008;expected=0x81;break;default:throw std::invalid_argument("Fan mode");}if(current==expected)return;if(mode!=FanMode::Auto&&current!=0x41)throw std::runtime_error("Start from AUTO");require_ac50();if(!fan_profile_stable(initial_profile,get_profile()))throw std::runtime_error("Profile changed");call(w,L"SetGamingFanBehavior",cmd,true);Sleep(1000);if(!fan_profile_stable(initial_profile,get_profile()))throw std::runtime_error("Profile changed");if(behavior(w)!=expected)throw std::runtime_error("Fan readback mismatch; inspect and restore AUTO");}
void set_manual_fans(ManualFan f,unsigned c,unsigned g){
 const auto command=fan_manual_command(f);const auto expected=fan_manual_expected(f);
 const bool cpu=f!=ManualFan::Gpu,gpu=f!=ManualFan::Cpu;
 const auto cc=cpu?fan_speed_command(ManualFan::Cpu,c):0,gg=gpu?fan_speed_command(ManualFan::Gpu,g):0;
 OperationLock lock;require_ac50();
 const auto initial_profile=get_profile();
 Wmi w(L"ROOT\\WMI");auto old=read(w);const bool already_manual=old.behavior==expected;if(old.behavior!=0x41&&!already_manual)throw std::runtime_error("Start from AUTO or the same manual mode");
 auto guard=[&]{require_ac50();if(!fan_profile_stable(initial_profile,get_profile()))throw std::runtime_error("Profile changed");auto t=sensor_value(call(w,L"GetGamingSysInfo",0x101),true);if(!t||*t>=80)throw std::runtime_error("CPU temperature guard");auto gt=sensor_value(call(w,L"GetGamingSysInfo",0xa01),true);if(gt&&*gt>=80)throw std::runtime_error("GPU temperature guard");};
 bool attempted=false;
 try{guard();if(cpu&&(!already_manual||old.cpu_percent!=c)){attempted=true;call(w,L"SetGamingFanSpeed",cc,true);if(speed(w,1)!=c)throw std::runtime_error("CPU speed readback mismatch");}if(gpu&&(!already_manual||old.gpu_percent!=g)){guard();attempted=true;call(w,L"SetGamingFanSpeed",gg,true);if(speed(w,4)!=g)throw std::runtime_error("GPU speed readback mismatch");}guard();if(behavior(w)!=old.behavior)throw std::runtime_error("Fan mode changed unexpectedly");if(!already_manual){attempted=true;call(w,L"SetGamingFanBehavior",command,true);Sleep(1000);}guard();auto now=read(w);if(now.behavior!=expected||(cpu&&now.cpu_percent!=c)||(gpu&&now.gpu_percent!=g))throw std::runtime_error("Manual fan readback mismatch");}
 catch(...){if(attempted){try{require_ac50();call(w,L"SetGamingFanBehavior",0x410009,true);if(behavior(w)!=0x41)throw std::runtime_error("AUTO not confirmed");}catch(...){throw std::runtime_error("Manual fan failed and AUTO recovery not confirmed; restore AUTO immediately");}}throw;}
}
}
