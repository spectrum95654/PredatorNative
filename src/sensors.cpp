#include "predator/sensors.hpp"
#include "predator/protocol.hpp"
#include "predator/platform.hpp"
#include "predator/wmi.hpp"
namespace predator {
std::optional<uint16_t> read_sensor(SensorChannel channel,const std::atomic<bool>* active){
 if(!sensor_read_allowed(active))return {};OperationLock lock;if(!sensor_read_allowed(active))return {};
 require_supported_machine();if(!sensor_read_allowed(active))return {};Wmi w(L"ROOT\\WMI");
 uint32_t selector=0;bool temperature=false;
 switch(channel){case SensorChannel::CpuTemperature:selector=0x0101;temperature=true;break;case SensorChannel::CpuRpm:selector=0x0201;break;case SensorChannel::GpuTemperature:selector=0x0a01;temperature=true;break;case SensorChannel::GpuRpm:selector=0x0601;break;default:return {};}
 if(!sensor_read_allowed(active))return {};
 return sensor_value(w.acer_call(L"AcerGamingFunction",L"GetGamingSysInfo",selector),temperature);
}
Sensors read_sensors(bool gpu,bool aux,const std::atomic<bool>* active){if(!sensor_read_allowed(active))return {};OperationLock lock;if(!sensor_read_allowed(active))return {};require_supported_machine();if(!sensor_read_allowed(active))return {};Wmi w(L"ROOT\\WMI");auto get=[&](uint32_t s,bool t)->std::optional<uint16_t>{if(!sensor_read_allowed(active))return {};return sensor_value(w.acer_call(L"AcerGamingFunction",L"GetGamingSysInfo",s),t);};Sensors out;out.cpu_c=get(0x0101,true);out.cpu_rpm=get(0x0201,false);out.gpu_rpm=get(0x0601,false);if(aux)out.auxiliary_c=get(0x0301,true);if(gpu)out.gpu_c=get(0x0a01,true);return out;}}
