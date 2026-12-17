#pragma once
#include <windows.h>
#include <optional>
#include <cstdint>
// Optional NVIDIA driver API, no build-time SDK or redistributable.
// Invoked only while a visible GUI requests telemetry. No writes, no GPU load test.
namespace gpu_telemetry {
struct Sample {std::optional<unsigned> temperature,utilization,milliwatts;std::optional<unsigned long long> used,total;};
inline Sample read(bool only_temperature=false){
 Sample s;HMODULE lib=LoadLibraryExW(L"nvml.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
 if(!lib)return s;
 struct Module {HMODULE value;~Module(){FreeLibrary(value);}} module{lib};
 using Init=int(*)();using Shutdown=int(*)();using Device=void*;using GetDevice=int(*)(unsigned,Device*);using GetTemp=int(*)(Device,unsigned,unsigned*);using GetUnsigned=int(*)(Device,unsigned*);
 struct Util{unsigned gpu,memory;};struct Memory{unsigned long long total,free,used;};
 using GetUtil=int(*)(Device,Util*);using GetMemory=int(*)(Device,Memory*);
 auto init=reinterpret_cast<Init>(GetProcAddress(lib,"nvmlInit_v2"));
 auto shutdown=reinterpret_cast<Shutdown>(GetProcAddress(lib,"nvmlShutdown"));
 auto device=reinterpret_cast<GetDevice>(GetProcAddress(lib,"nvmlDeviceGetHandleByIndex_v2"));
 if(!init||!shutdown||!device||init()!=0)return s;
 struct Session{Shutdown close;~Session(){close();}} session{shutdown};
 Device gpu{};if(device(0,&gpu)!=0)return s;
 unsigned value=0;auto temp=reinterpret_cast<GetTemp>(GetProcAddress(lib,"nvmlDeviceGetTemperature"));
 if(temp&&temp(gpu,0,&value)==0&&value>0&&value<=125)s.temperature=value;
 if(only_temperature)return s;
 auto util=reinterpret_cast<GetUtil>(GetProcAddress(lib,"nvmlDeviceGetUtilizationRates"));Util u{};if(util&&util(gpu,&u)==0&&u.gpu<=100)s.utilization=u.gpu;
 auto mem=reinterpret_cast<GetMemory>(GetProcAddress(lib,"nvmlDeviceGetMemoryInfo"));Memory m{};if(mem&&mem(gpu,&m)==0&&m.total&&m.used<=m.total){s.used=m.used;s.total=m.total;}
 auto power=reinterpret_cast<GetUnsigned>(GetProcAddress(lib,"nvmlDeviceGetPowerUsage"));if(power&&power(gpu,&value)==0)s.milliwatts=value;
 return s;
}
}
