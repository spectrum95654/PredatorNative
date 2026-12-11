#include "predator/lighting.hpp"
#include "predator/platform.hpp"
#include <windows.h>
extern "C" {
#include <hidsdi.h>
#include <hidpi.h>
}
#include <setupapi.h>
#include <vector>
#include <cstddef>
#include <stdexcept>
namespace predator { namespace {
struct DeviceSet { HDEVINFO h; ~DeviceSet(){if(h!=INVALID_HANDLE_VALUE)SetupDiDestroyDeviceInfoList(h);} };
struct Handle { HANDLE h=INVALID_HANDLE_VALUE; ~Handle(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);} Handle()=default;Handle(const Handle&)=delete;Handle& operator=(const Handle&)=delete; };
class Ene {
 Handle handle;
public:
 Ene(){GUID guid{};HidD_GetHidGuid(&guid);DeviceSet set{SetupDiGetClassDevsW(&guid,nullptr,nullptr,DIGCF_PRESENT|DIGCF_DEVICEINTERFACE)};if(set.h==INVALID_HANDLE_VALUE)throw std::runtime_error("HID enumeration failed");
 for(DWORD i=0;;++i){SP_DEVICE_INTERFACE_DATA d{};d.cbSize=sizeof(d);if(!SetupDiEnumDeviceInterfaces(set.h,nullptr,&guid,i,&d)){if(GetLastError()==ERROR_NO_MORE_ITEMS)break;throw std::runtime_error("HID enumeration incomplete");}DWORD n=0;SetupDiGetDeviceInterfaceDetailW(set.h,&d,nullptr,0,&n,nullptr);if(n<sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W))continue;std::vector<std::byte> buf(n);auto* detail=reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(buf.data());detail->cbSize=sizeof(*detail);if(!SetupDiGetDeviceInterfaceDetailW(set.h,&d,detail,n,nullptr,nullptr))continue;
 Handle candidate;candidate.h=CreateFileW(detail->DevicePath,0,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);if(candidate.h==INVALID_HANDLE_VALUE)continue;HIDD_ATTRIBUTES a{};a.Size=sizeof(a);if(!HidD_GetAttributes(candidate.h,&a)||a.VendorID!=0x0cf2||a.ProductID!=0x5130)continue;PHIDP_PREPARSED_DATA pp=nullptr;if(!HidD_GetPreparsedData(candidate.h,&pp))continue;HIDP_CAPS c{};auto status=HidP_GetCaps(pp,&c);HidD_FreePreparsedData(pp);if(status!=HIDP_STATUS_SUCCESS||c.UsagePage!=0xff5a||c.Usage!=1||c.FeatureReportByteLength!=11)continue;
 if(handle.h!=INVALID_HANDLE_VALUE)throw std::runtime_error("Multiple ENE controllers");handle.h=CreateFileW(detail->DevicePath,GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);if(handle.h==INVALID_HANDLE_VALUE)throw std::runtime_error("ENE access denied");
 }if(handle.h==INVALID_HANDLE_VALUE)throw std::runtime_error("Validated ENE controller not found");}
 LedReport get(unsigned id){LedReport r{};r[0]=static_cast<std::uint8_t>(id);if(!HidD_GetFeature(handle.h,r.data(),static_cast<ULONG>(r.size())))throw std::runtime_error("ENE GetFeature failed");return r;}
 void send(LedReport r){if(!HidD_SetFeature(handle.h,r.data(),static_cast<ULONG>(r.size())))throw std::runtime_error("ENE SetFeature failed");Sleep(20);}
 LedCaps caps(LedTarget t){send(led_select(t));return parse_led_caps(get(0xa3),t);}
};
}
std::array<LedCaps,3> lighting_capabilities(){require_supported_machine();OperationLock lock;Ene e;validate_led_targets(e.get(0xa1));return {e.caps(LedTarget::Keyboard),e.caps(LedTarget::Button),e.caps(LedTarget::Lid)};}
std::array<std::optional<LedReport>,3> probe_lighting_reports(){
 require_supported_machine();OperationLock lock;Ene e;validate_led_targets(e.get(0xa1));
 std::array<std::optional<LedReport>,3> out{};
 const std::array<LedTarget,3> targets{LedTarget::Keyboard,LedTarget::Button,LedTarget::Lid};
 for(size_t i=0;i<targets.size();++i){try{(void)e.caps(targets[i]);out[i]=e.get(0xa4);}catch(const std::runtime_error&){}}
 return out;
}
void set_lights(const std::vector<LedSettings>& settings){
 if(settings.empty())return;
 std::vector<LedReport> reports;unsigned masks[3]{};
 for(const auto& s:settings){reports.push_back(led_effect(s));unsigned i=s.target==LedTarget::Keyboard?0:s.target==LedTarget::Button?1:2;if(masks[i]&s.mask)throw std::invalid_argument("Overlapping LED zones");masks[i]|=s.mask;}
 require_supported_machine();OperationLock lock;require_ac50();Ene e;validate_led_targets(e.get(0xa1));
 for(auto t:{LedTarget::Keyboard,LedTarget::Button,LedTarget::Lid}){bool used=false;for(const auto& s:settings)if(s.target==t)used=true;if(!used)continue;auto c=e.caps(t);for(size_t i=0;i<settings.size();++i)if(settings[i].target==t)reports[i]=led_wire_effect(settings[i],c);}
 // A4 addresses its target explicitly. Select it again before each group for compatibility.
 for(size_t i=0;i<reports.size();++i){require_ac50();e.send(led_select(settings[i].target));e.send(reports[i]);}
}
void set_light(const LedSettings& settings){set_lights({settings});}
void set_static_light(LedTarget t,unsigned mask,unsigned brightness,LedColor color){set_light({t,mask,LedEffect::Direct,brightness,0,0,color});}
}
