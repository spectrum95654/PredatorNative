#include "predator/keyboard.hpp"
#include "predator/hid.hpp"
#include "predator/platform.hpp"
#include <stdexcept>
#include <string>
namespace predator {namespace {
constexpr DWORD delays[]={20,60,120};
// Retrying a read is safe; never send the setting twice. Distinguish stale
// version/status headers and allow a longer response window on later reads.
void init_keyboard(HidCollection& h){
 for(unsigned i=0;i<3;++i){try{validate_keyboard_init(h.exchange(keyboard_init(),delays[i]));return;}catch(const std::runtime_error& e){if(i==2)throw std::runtime_error(std::string("Timer init: ")+e.what());}}
}
KeyboardState read_timer(HidCollection& h){
 for(unsigned i=0;i<3;++i){try{return decode_keyboard(h.exchange(keyboard_read(),delays[i]));}catch(const std::runtime_error& e){if(i==2)throw std::runtime_error(std::string("Timer read: ")+e.what());}}
 throw std::runtime_error("Timer read failed");
}
void validate_timer_state(const KeyboardState& s){if(s.state!=1||s.brightness>100||(s.timeout!=0&&s.timeout!=30))throw std::runtime_error("Unexpected timer state; state="+std::to_string(s.state)+", brightness="+std::to_string(s.brightness)+", timeout="+std::to_string(s.timeout));}
}
KeyboardState read_keyboard(){OperationLock l;require_supported_machine();HidCollection h;init_keyboard(h);auto s=read_timer(h);validate_timer_state(s);return s;}
void set_keyboard_timeout(unsigned t){
 if(t!=0&&t!=30)throw std::invalid_argument("Timeout 0 or 30");
 OperationLock l;require_supported_machine();require_ac50();HidCollection h;init_keyboard(h);
 auto old=read_timer(h);validate_timer_state(old);if(old.timeout==t)return;
 require_ac50();std::string ack;
 // An invalid write reply is not proof that the EC rejected the command.
 // Always verify the new state, but do not repeat the write.
 try{(void)decode_keyboard(h.exchange(keyboard_write(old.brightness,t),60));}catch(const std::runtime_error& e){ack=e.what();}
 try{auto now=read_timer(h);validate_timer_state(now);if(now.brightness!=old.brightness||now.timeout!=t)throw std::runtime_error("Readback mismatch: brightness="+std::to_string(now.brightness)+", timeout="+std::to_string(now.timeout));}
 catch(const std::runtime_error& e){throw std::runtime_error(std::string("Timer verification: ")+e.what()+(ack.empty()?"":"; write reply: "+ack));}
}
}

namespace predator {LockKeys lock_keys_for_current_thread(){return {(GetKeyState(VK_CAPITAL)&1)!=0,(GetKeyState(VK_NUMLOCK)&1)!=0};}}
namespace predator {
RawLockKeyMonitor::RawLockKeyMonitor(HWND receiver){if(!IsWindow(receiver))throw std::invalid_argument("Raw input receiver");RAWINPUTDEVICE device{1,6,RIDEV_INPUTSINK,receiver};if(!RegisterRawInputDevices(&device,1,sizeof(device)))throw std::runtime_error("Raw keyboard registration failed");}
RawLockKeyMonitor::~RawLockKeyMonitor(){RAWINPUTDEVICE device{1,6,RIDEV_REMOVE,nullptr};RegisterRawInputDevices(&device,1,sizeof(device));}
std::optional<LockKey> RawLockKeyMonitor::released(LPARAM input){RAWINPUT raw{};UINT size=sizeof(raw);auto n=GetRawInputData(reinterpret_cast<HRAWINPUT>(input),RID_INPUT,&raw,&size,sizeof(RAWINPUTHEADER));if(n==static_cast<UINT>(-1)||n<sizeof(RAWINPUTHEADER)+sizeof(RAWKEYBOARD)||raw.header.dwType!=RIM_TYPEKEYBOARD||!(raw.data.keyboard.Flags&RI_KEY_BREAK))return {};switch(raw.data.keyboard.VKey){case VK_CAPITAL:return LockKey::Caps;case VK_NUMLOCK:return LockKey::Num;default:return {};}}
std::optional<SpecialKey> RawLockKeyMonitor::special_released(LPARAM input){
 RAWINPUT raw{};UINT size=sizeof(raw);auto n=GetRawInputData(reinterpret_cast<HRAWINPUT>(input),RID_INPUT,&raw,&size,sizeof(RAWINPUTHEADER));
 if(n==static_cast<UINT>(-1)||n<sizeof(RAWINPUTHEADER)+sizeof(RAWKEYBOARD)||raw.header.dwType!=RIM_TYPEKEYBOARD||!raw.header.hDevice)return {};
 wchar_t path[512]{};UINT len=512;auto r=GetRawInputDeviceInfoW(raw.header.hDevice,RIDI_DEVICENAME,path,&len);if(r==static_cast<UINT>(-1)||r>=512)return {};
 const auto& k=raw.data.keyboard;return decode_special_key(path,k.MakeCode,k.VKey,k.Flags);
}
}
