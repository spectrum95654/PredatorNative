#include "predator/profiles.hpp"
#include "predator/hid.hpp"
#include "predator/platform.hpp"
#include "predator/power_protocol.hpp"
#include <stdexcept>
namespace predator {
namespace {
Profile read(HidCollection& h){auto p=parse_profile(h.exchange(profile_read()));if(!p)throw std::runtime_error("Unexpected profile response");return *p;}
void write_and_verify(HidCollection& h,Profile p){
 auto ack=h.exchange(profile_write(p));bool known=ack[0]==0xa0&&ack[1]==0&&ack[2]==0xe0&&ack[3]==1&&ack[4]==0;
 Sleep(1000);if(read(h)!=p)throw std::runtime_error("Profile readback mismatch");
 Sleep(1500);if(read(h)!=p)throw std::runtime_error("Profile did not persist");
 if(!known)throw std::runtime_error("Profile readback matched but ACK unrecognized; inspect manually");
}
struct Source {uint8_t raw,ac,battery;};
Source source(HidCollection& h){auto raw=parse_ac_status(h.exchange(ac_status_request()));if(!raw)throw std::runtime_error("Unexpected GetACStatus response");auto p=power_status();return {*raw,p.ACLineStatus,p.BatteryLifePercent};}
bool same_source(Source a,Source b){return a.raw==b.raw&&a.ac==b.ac;}
std::optional<ProfileTransition> cycle(bool legacy){
 OperationLock lock;require_supported_machine();require_isolated();HidCollection h;
 const auto initial=source(h);if(legacy&&!ac_cycle_allowed(initial.raw,initial.ac,initial.battery))return {};
 const auto before=read(h);const auto next=next_available_profile(before,initial.raw,initial.ac,initial.battery);if(!next)return {};
 require_isolated();if(read(h)!=before)throw std::runtime_error("Profile changed externally; cycle cancelled");
 const auto again=source(h);if(!same_source(initial,again)||!profile_write_allowed(*next,again.raw,again.ac,again.battery)||(legacy&&!ac_cycle_allowed(again.raw,again.ac,again.battery)))return {};
 write_and_verify(h,*next);return ProfileTransition{before,*next};
}
}
Profile get_profile(){OperationLock lock;require_supported_machine();HidCollection h;return read(h);}
void set_profile(Profile p){
 OperationLock lock;require_supported_machine();require_isolated();HidCollection h;const auto initial=source(h);
 if(!profile_write_allowed(p,initial.raw,initial.ac,initial.battery))throw std::runtime_error("Profile incompatible with power state");
 if(read(h)==p)return;require_isolated();const auto again=source(h);
 if(!same_source(initial,again)||!profile_write_allowed(p,again.raw,again.ac,again.battery))throw std::runtime_error("Power state changed");write_and_verify(h,p);
}
std::optional<ProfileTransition> cycle_profile(){return cycle(false);}
std::optional<ProfileTransition> cycle_profile_on_ac(){return cycle(true);}
}
