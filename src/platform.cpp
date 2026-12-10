#include "predator/platform.hpp"
#include "predator/wmi.hpp"
#include <stdexcept>
#include <string>
#include <cwchar>
#include <mutex>
namespace predator {
// The model and BIOS cannot change during normal execution. Cache only a
// successful validation for this process; a failed check never authorizes I/O.
void require_supported_machine(){static std::once_flag verified;std::call_once(verified,[]{Wmi w(L"ROOT\\CIMV2");auto m=w.query(L"SELECT Model FROM Win32_ComputerSystem");auto b=w.query(L"SELECT SMBIOSBIOSVersion FROM Win32_BIOS");if(m.size()!=1||b.size()!=1||wmi_text(m[0].Get(),L"Model").find(L"PHN16-73")==std::wstring::npos||_wcsicmp(wmi_text(b[0].Get(),L"SMBIOSBIOSVersion").c_str(),L"V1.28")!=0)throw std::runtime_error("Unsupported machine or BIOS (PHN16-73 / V1.28 only)");});}
SYSTEM_POWER_STATUS power_status(){SYSTEM_POWER_STATUS p{};if(!GetSystemPowerStatus(&p))throw std::runtime_error("GetSystemPowerStatus failed");return p;}
void require_ac50(){auto p=power_status();if(p.ACLineStatus!=1||p.BatteryLifePercent<50||p.BatteryLifePercent>100)throw std::runtime_error("AC and >=50% battery required; use original charger");}
OperationLock::OperationLock(){h_=CreateMutexW(nullptr,FALSE,L"Global\\PredatorNative_PHN16_73_Transaction");if(!h_)throw std::runtime_error("Mutex creation failed");auto r=WaitForSingleObject(h_,5000);if(r!=WAIT_OBJECT_0&&r!=WAIT_ABANDONED){CloseHandle(h_);h_=nullptr;throw std::runtime_error("Another transaction active");}}
OperationLock::~OperationLock(){if(h_){ReleaseMutex(h_);CloseHandle(h_);}}
}
