#include "predator/keyboard.hpp"
#include "predator/hid.hpp"
#include "predator/platform.hpp"
#include <stdexcept>
namespace predator {namespace {
// Match the original timer experiment: version query, then indexed status.
void init_keyboard(HidCollection& h){for(unsigned attempt=0;;++attempt){try{validate_keyboard_init(h.exchange(keyboard_init()));Sleep(20);return;}catch(const std::runtime_error&){if(attempt==2)throw;Sleep(50);}}}
KeyboardState read_timer(HidCollection& h){for(unsigned attempt=0;;++attempt){try{return decode_keyboard(h.exchange(keyboard_read()));}catch(const std::runtime_error&){if(attempt==2)throw;Sleep(50);}}}
}
KeyboardState read_keyboard(){OperationLock l;require_supported_machine();HidCollection h;init_keyboard(h);return read_timer(h);}
void set_keyboard_timeout(unsigned t){if(t!=0&&t!=30)throw std::invalid_argument("Timeout 0 or 30");OperationLock l;require_supported_machine();require_ac50();HidCollection h;init_keyboard(h);auto old=read_timer(h);if(old.state!=1||old.brightness>100||(old.timeout!=0&&old.timeout!=30))throw std::runtime_error("Unexpected keyboard state; no write");if(old.timeout==t)return;require_ac50();decode_keyboard(h.exchange(keyboard_write(old.brightness,t)));Sleep(20);auto now=read_timer(h);if(now.state!=1||now.brightness!=old.brightness||now.timeout!=t)throw std::runtime_error("Keyboard readback mismatch");}}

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
