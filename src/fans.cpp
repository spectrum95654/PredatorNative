#include "predator/fans.hpp"
#include "predator/wmi.hpp"
#include "predator/platform.hpp"
#include <stdexcept>
namespace predator {
namespace {
uint64_t call(Wmi& w,const wchar_t* m,uint64_t v,bool wr=false){return w.acer_call(L"AcerGamingFunction",m,v,wr);}
uint16_t behavior(Wmi& w){return static_cast<uint16_t>(call(w,L"GetGamingFanBehavior",9)>>8);}
uint16_t speed(Wmi& w,unsigned channel){return static_cast<uint16_t>(call(w,L"GetGamingFanSpeed",channel)>>8);}
bool manual(uint16_t b){return b==0x43||b==0xc1||b==0xc3;}
bool known(uint16_t b){return manual(b)||b==0x41||b==0x82||b==0x42||b==0x81;}
FansState read(Wmi& w,uint16_t b){FansState state{b,0xffff,0xffff};if(manual(b)){state.cpu_percent=speed(w,1);state.gpu_percent=speed(w,4);}return state;}
}
FansState read_fans(){OperationLock lock;Wmi w(L"ROOT\\WMI");return read(w,behavior(w));}
FansState configure_fans(uint16_t expected,unsigned mask,bool maximum,unsigned c,unsigned g,int channel){
 if(mask>3||c>100||g>100||channel< -1||channel>1||(maximum&&mask)||(channel>=0&&!(mask&(1u<<channel))))throw std::invalid_argument("Fan request");
 OperationLock lock;Wmi w(L"ROOT\\WMI");uint16_t b=0xffff;try{b=behavior(w);}catch(...){if(mask||maximum)throw;}if((mask||maximum)&&(!known(b)||(expected&&b!=expected)))throw std::runtime_error("Fan behavior changed");
 auto thermal_guard=[&]{auto t=sensor_value(call(w,L"GetGamingSysInfo",0x101),true);if(!t||!*t||*t>=80)throw std::runtime_error("CPU temperature guard");auto gt=sensor_value(call(w,L"GetGamingSysInfo",0xa01),true);if(gt&&*gt>=80)throw std::runtime_error("GPU temperature guard");};
 const auto f=mask==1?ManualFan::Cpu:mask==2?ManualFan::Gpu:ManualFan::Both;
 const auto target=static_cast<uint16_t>(mask?fan_manual_expected(f):maximum?0x82:0x41);
 bool attempted=false;
 auto mode=[&](uint64_t cmd,uint16_t wanted){attempted=true;call(w,L"SetGamingFanBehavior",cmd,true);Sleep(1000);if(behavior(w)!=wanted)throw std::runtime_error("Fan behavior readback mismatch");b=wanted;};
 try{
  if(!mask){if(b!=target){if(b!=0x41)mode(0x410009,0x41);if(maximum)mode(0x820009,0x82);}return {b,0xffff,0xffff};}
  FansState old{b,0xffff,0xffff};
  if(channel>=0){if(b!=target)throw std::runtime_error("Manual mode no longer confirmed");old.cpu_percent=static_cast<uint16_t>(c);old.gpu_percent=static_cast<uint16_t>(g);if(channel==0)old.cpu_percent=speed(w,1);else old.gpu_percent=speed(w,4);if(old.cpu_percent>100||old.gpu_percent>100)throw std::runtime_error("Manual mode no longer confirmed");}
  else old=read(w,b);
  if(channel!=0&&old.cpu_percent<=100)c=old.cpu_percent;if(channel!=1&&old.gpu_percent<=100)g=old.gpu_percent;
  if(b!=target&&b!=0x41)mode(0x410009,0x41);
  thermal_guard();
  if((mask&1u)&&channel!=1){if(b!=target||old.cpu_percent!=c){attempted=true;call(w,L"SetGamingFanSpeed",fan_speed_command(ManualFan::Cpu,c),true);if(speed(w,1)!=c)throw std::runtime_error("CPU speed readback mismatch");}old.cpu_percent=static_cast<uint16_t>(c);}
  if((mask&2u)&&channel!=0){if(b!=target||old.gpu_percent!=g){thermal_guard();attempted=true;call(w,L"SetGamingFanSpeed",fan_speed_command(ManualFan::Gpu,g),true);if(speed(w,4)!=g)throw std::runtime_error("GPU speed readback mismatch");}old.gpu_percent=static_cast<uint16_t>(g);}
  thermal_guard();if(behavior(w)!=b)throw std::runtime_error("Fan mode changed unexpectedly");if(b!=target){mode(fan_manual_command(f),target);auto confirmed=read(w,b);if(((mask&1u)&&confirmed.cpu_percent!=c)||((mask&2u)&&confirmed.gpu_percent!=g))throw std::runtime_error("Manual speed after mode change mismatch");old=confirmed;}
  thermal_guard();return {b,old.cpu_percent<=100?old.cpu_percent:speed(w,1),old.gpu_percent<=100?old.gpu_percent:speed(w,4)};
 }catch(...){if(attempted){try{call(w,L"SetGamingFanBehavior",0x410009,true);Sleep(1000);if(behavior(w)!=0x41)throw std::runtime_error("AUTO not confirmed");}catch(...){throw std::runtime_error("Fan transaction failed; AUTO recovery not confirmed; restore AUTO immediately");}}throw;}
}
}
