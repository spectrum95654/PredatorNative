#include "predator/telemetry.hpp"
#include <stdexcept>
#include <cmath>
namespace predator {
Memory memory(){MEMORYSTATUSEX m{};m.dwLength=sizeof(m);if(!GlobalMemoryStatusEx(&m))throw std::runtime_error("Memory status failed");return {m.ullTotalPhys,m.ullAvailPhys};}
CpuCounters::CpuCounters(){if(PdhOpenQueryW(nullptr,0,&q_)!=ERROR_SUCCESS)throw std::runtime_error("PdhOpenQuery failed");const wchar_t* paths[]={L"\\Processor(_Total)\\% Processor Time",L"\\Processor Information(_Total)\\% Processor Performance",L"\\Processor Information(_Total)\\Processor Frequency",L"\\Processor Information(_Total)\\% Processor Utility"};for(size_t i=0;i<counters_.size();++i)if(PdhAddEnglishCounterW(q_,paths[i],0,&counters_[i])!=ERROR_SUCCESS)counters_[i]=nullptr;if(PdhCollectQueryData(q_)!=ERROR_SUCCESS){PdhCloseQuery(q_);q_=nullptr;throw std::runtime_error("PDH baseline failed");}}
CpuCounters::~CpuCounters(){if(q_)PdhCloseQuery(q_);}
CpuSample CpuCounters::sample(){if(PdhCollectQueryData(q_)!=ERROR_SUCCESS)throw std::runtime_error("PDH sample failed");auto get=[&](size_t i)->std::optional<double>{if(!counters_[i])return {};PDH_FMT_COUNTERVALUE v{};if(PdhGetFormattedCounterValue(counters_[i],PDH_FMT_DOUBLE|PDH_FMT_NOCAP100,nullptr,&v)!=ERROR_SUCCESS||(v.CStatus!=0&&v.CStatus!=1)||!std::isfinite(v.doubleValue))return {};return v.doubleValue;};return {get(0),get(1),get(2),get(3)};}
}

#include "predator/wmi.hpp"
namespace predator {std::vector<MemoryModule> memory_inventory(){Wmi w(L"ROOT\\CIMV2");std::vector<MemoryModule> out;for(auto& row:w.query(L"SELECT DeviceLocator,Manufacturer,PartNumber,Capacity,ConfiguredClockSpeed,ConfiguredVoltage FROM Win32_PhysicalMemory")){MemoryModule m{};auto str=[&](const wchar_t* n){try{return wmi_text(row.Get(),n);}catch(...){return std::wstring{};}};auto num=[&](const wchar_t* n)->std::optional<uint64_t>{try{auto v=wmi_number(row.Get(),n);if(v&&v!=0xffffffffULL)return v;}catch(...){}return {};};m.locator=str(L"DeviceLocator");m.manufacturer=str(L"Manufacturer");m.part=str(L"PartNumber");m.capacity=wmi_number(row.Get(),L"Capacity");m.configured_mt_s=num(L"ConfiguredClockSpeed");m.voltage_mv=num(L"ConfiguredVoltage");out.push_back(m);}return out;}}
