#include "predator/graphics.hpp"
#include "predator/wmi.hpp"
#include "predator/protocol.hpp"
#include <dxgi.h>
#include <map>
#include <tuple>
#include <regex>
#include <limits>
namespace predator {
std::vector<Adapter> adapters(){ComPtr<IDXGIFactory1> f;hr_check(CreateDXGIFactory1(IID_PPV_ARGS(f.GetAddressOf())),"DXGI factory");std::vector<Adapter> out;for(UINT i=0;;++i){ComPtr<IDXGIAdapter1>a;auto hr=f->EnumAdapters1(i,a.GetAddressOf());if(hr==DXGI_ERROR_NOT_FOUND)break;hr_check(hr,"DXGI EnumAdapters1");DXGI_ADAPTER_DESC1 d{};hr_check(a->GetDesc1(&d),"DXGI GetDesc1");out.push_back({luid_name(static_cast<uint32_t>(d.AdapterLuid.HighPart),d.AdapterLuid.LowPart),d.Description,d.VendorId,d.DeviceId,d.Flags,d.DedicatedVideoMemory,d.SharedSystemMemory});}return out;}
GraphicsSample graphics_sample(){Wmi w(L"ROOT\\CIMV2");GraphicsSample s;using Key=std::tuple<std::wstring,uint32_t,uint32_t>;std::map<Key,GpuUsage> totals;auto engines=w.query(L"SELECT Name, UtilizationPercentage FROM Win32_PerfFormattedData_GPUPerformanceCounters_GPUEngine");for(auto& o:engines){try{auto key=parse_engine(wmi_text(o.Get(),L"Name"));if(!key){++s.rejected;continue;}auto u=wmi_number(o.Get(),L"UtilizationPercentage");auto l=luid_name(key->high,key->low);auto& g=totals[{l,key->phys,key->engine}];g.luid=l;g.phys=key->phys;g.engine=key->engine;if(g.kind.empty())g.kind=key->kind;else if(g.kind!=key->kind)g.kind=L"Mixto";g.busiest+=static_cast<double>(u);++s.parsed;if(key->kind==L"SinTipo")++s.untyped;}catch(...){++s.rejected;}}
 std::map<std::wstring,GpuUsage> max;for(auto& entry:totals){auto& g=entry.second;auto it=max.find(g.luid);if(it==max.end()||g.busiest>it->second.busiest)max[g.luid]=g;}for(auto& entry:max)s.activity.push_back(entry.second);
 static const std::wregex memre(L"^luid_0x([0-9a-f]{1,8})_0x([0-9a-f]{1,8})_phys_([0-9]+)$",std::regex::icase);for(auto& o:w.query(L"SELECT Name, DedicatedUsage, SharedUsage, TotalCommitted FROM Win32_PerfFormattedData_GPUPerformanceCounters_GPUAdapterMemory")){auto name=wmi_text(o.Get(),L"Name");std::wsmatch m;if(!std::regex_match(name,m,memre))continue;auto phys=std::stoull(m[3].str());if(phys>0xffffffffULL)continue;s.memory.push_back({luid_name(static_cast<uint32_t>(std::stoul(m[1].str(),nullptr,16)),static_cast<uint32_t>(std::stoul(m[2].str(),nullptr,16))),static_cast<uint32_t>(phys),wmi_number(o.Get(),L"DedicatedUsage"),wmi_number(o.Get(),L"SharedUsage"),wmi_number(o.Get(),L"TotalCommitted")});}return s;}
}

#include "predator/sensors.hpp"
#include <utility>
namespace predator {GraphicsOverview graphics_overview(bool temp){GraphicsOverview o;o.raw=graphics_sample();auto list=adapters();std::optional<uint16_t> t;if(temp)t=read_sensors(true).gpu_c;for(auto& a:list){GpuOverview g{};g.adapter=a;for(auto& u:o.raw.activity)if(u.luid==a.luid&&o.raw.rejected==0&&u.busiest>=0&&u.busiest<=100)g.busiest_percent=u.busiest;for(auto& m:o.raw.memory)if(m.luid==a.luid)g.memory.push_back(m);if(a.vendor==0x10de&&a.device==0x2f58)g.temperature_c=t;o.adapters.push_back(std::move(g));}return o;}}
