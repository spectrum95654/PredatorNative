#include "predator/platform.hpp"
#include "predator/wmi.hpp"
#include <tlhelp32.h>
#include <winsvc.h>
#include <stdexcept>
#include <string>
#include <cwchar>
namespace predator {
void require_supported_machine(){Wmi w(L"ROOT\\CIMV2");auto m=w.query(L"SELECT Model FROM Win32_ComputerSystem");auto b=w.query(L"SELECT SMBIOSBIOSVersion FROM Win32_BIOS");if(m.size()!=1||b.size()!=1||wmi_text(m[0].Get(),L"Model").find(L"PHN16-73")==std::wstring::npos||_wcsicmp(wmi_text(b[0].Get(),L"SMBIOSBIOSVersion").c_str(),L"V1.28")!=0)throw std::runtime_error("Unsupported machine or BIOS (PHN16-73 / V1.28 only)");}
SYSTEM_POWER_STATUS power_status(){SYSTEM_POWER_STATUS p{};if(!GetSystemPowerStatus(&p))throw std::runtime_error("GetSystemPowerStatus failed");return p;}
void require_ac50(){auto p=power_status();if(p.ACLineStatus!=1||p.BatteryLifePercent<50||p.BatteryLifePercent>100)throw std::runtime_error("AC and >=50% battery required; use original charger");}
void require_isolated(){static const wchar_t* names[]={L"AASSvc",L"AcerCCAgentSvis",L"AcerDIAgentSvis",L"AcerLightingService",L"AcerQAAgentSvis",L"AcerServiceSvc",L"ASMSvc"};SC_HANDLE scm=OpenSCManagerW(nullptr,nullptr,SC_MANAGER_CONNECT);if(!scm)throw std::runtime_error("OpenSCManager failed");try{for(auto name:names){SC_HANDLE h=OpenServiceW(scm,name,SERVICE_QUERY_STATUS);if(!h){if(GetLastError()==ERROR_SERVICE_DOES_NOT_EXIST)continue;throw std::runtime_error("Unable to inspect Acer service");}SERVICE_STATUS s{};BOOL ok=QueryServiceStatus(h,&s);CloseServiceHandle(h);if(!ok||s.dwCurrentState!=SERVICE_STOPPED)throw std::runtime_error("Acer service active or unknown; no write");}}catch(...){CloseServiceHandle(scm);throw;}CloseServiceHandle(scm);
 static const wchar_t* procs[]={L"AcerCentralService.exe",L"AcerAgentService.exe",L"AcerHardwareService.exe",L"AcerCCAgent.exe",L"AcerDIAgent.exe",L"AcerLightingService.exe",L"AcerQAAgent.exe",L"AcerServiceWrapper.exe",L"AcerService.exe",L"AcerSystemCentralService.exe",L"AcerSysMonitorService.exe",L"AcerSysHardwareService.exe",L"PredatorSense.exe",L"PredatorSenseLauncher.exe",L"AQAUserPS.exe",L"ACCUserPS.exe",L"SenseOverlay.exe",L"OpenRGB.exe"};HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);if(snap==INVALID_HANDLE_VALUE)throw std::runtime_error("Process snapshot failed");PROCESSENTRY32W p{};p.dwSize=sizeof(p);if(!Process32FirstW(snap,&p)){CloseHandle(snap);throw std::runtime_error("Process enumeration failed");}do{for(auto n:procs)if(_wcsicmp(n,p.szExeFile)==0){CloseHandle(snap);throw std::runtime_error("Acer/OpenRGB process active; no write");}}while(Process32NextW(snap,&p));auto err=GetLastError();CloseHandle(snap);if(err!=ERROR_NO_MORE_FILES)throw std::runtime_error("Incomplete process enumeration");}
OperationLock::OperationLock(){h_=CreateMutexW(nullptr,FALSE,L"Global\\PredatorNative_PHN16_73_Transaction");if(!h_)throw std::runtime_error("Mutex creation failed");auto r=WaitForSingleObject(h_,5000);if(r!=WAIT_OBJECT_0&&r!=WAIT_ABANDONED){CloseHandle(h_);h_=nullptr;throw std::runtime_error("Another transaction active");}}
OperationLock::~OperationLock(){if(h_){ReleaseMutex(h_);CloseHandle(h_);}}
}
