#pragma once
#include <windows.h>
#include <wbemidl.h>
#include <wrl/client.h>
#include <cstdint>
#include <string>
#include <vector>
#include "predator/battery.hpp"
namespace predator {
using Microsoft::WRL::ComPtr;
using WmiObject=ComPtr<IWbemClassObject>;
void hr_check(HRESULT hr,const char* operation);
struct ComSession { ComSession();~ComSession();ComSession(const ComSession&)=delete;ComSession& operator=(const ComSession&)=delete; };
class Wmi {
 ComPtr<IWbemServices> svc_;
 // One class definition per short-lived COM session; never cache active instance or state.
 mutable std::wstring cached_class_;
 mutable WmiObject cached_def_;
public:
 explicit Wmi(const wchar_t* ns);
 std::vector<WmiObject> query(const std::wstring& wql) const;
 IWbemServices* services() const noexcept {return svc_.Get();}
 BatteryLimit battery_limit() const;
 std::optional<double> battery_temperature() const;
 void battery_set_limit(bool enabled) const;
 void battery_set_calibration(bool enabled) const;
private:
 void battery_set_function(unsigned mask,bool enabled) const;
public:
 uint64_t acer_call(const wchar_t* cls,const wchar_t* method,uint64_t value,bool write=false,const wchar_t* output=L"gmOutput") const;
};
std::wstring wmi_text(IWbemClassObject* o,const wchar_t* name);
uint64_t wmi_number(IWbemClassObject* o,const wchar_t* name);
}
