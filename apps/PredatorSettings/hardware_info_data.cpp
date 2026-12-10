#include <windows.h>
#include <setupapi.h>
#include <algorithm>
#include <array>
#include <cwchar>
#include <map>
#include <sstream>
#include <iomanip>
#include "hardware_info_data.hpp"
#include "predator/wmi.hpp"
#include "predator/mux.hpp"
namespace hardware_info {namespace {
using predator::Wmi;using predator::WmiObject;
const wchar_t* bios_key=L"HARDWARE\\DESCRIPTION\\System\\BIOS";
const wchar_t* cpu_key=L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0";
void add(Rows& r,std::wstring k,std::wstring v){r.emplace_back(std::move(k),v.empty()?unavailable:std::move(v));}
std::wstring reg(HKEY key,const wchar_t* sub,const wchar_t* value){wchar_t b[512]{};DWORD n=sizeof(b);if(RegGetValueW(key,sub,value,RRF_RT_REG_SZ,nullptr,b,&n)!=ERROR_SUCCESS)return unavailable;return b[0]?std::wstring(b):unavailable;}
std::wstring registry(const wchar_t* sub,const wchar_t* value){return reg(HKEY_LOCAL_MACHINE,sub,value);}
std::wstring text(const WmiObject& o,const wchar_t* n){try{return predator::wmi_text(o.Get(),n);}catch(...){return unavailable;}}
std::optional<std::uint64_t> number(const WmiObject& o,const wchar_t* n){try{return predator::wmi_number(o.Get(),n);}catch(...){return {};}}
std::wstring qty(std::optional<std::uint64_t> n,const wchar_t* unit){return n&&*n?std::to_wstring(*n)+unit:unavailable;}
std::wstring decimal(double n,const wchar_t* unit){std::wostringstream s;s<<std::fixed<<std::setprecision(2)<<n<<unit;return s.str();}
std::wstring capacity(std::optional<std::uint64_t> n){return n&&*n?decimal(static_cast<double>(*n)/1073741824.0,L" GiB"):unavailable;}
Smbios smbios(){constexpr DWORD rsmb=0x52534D42;auto n=GetSystemFirmwareTable(rsmb,0,nullptr,0);if(n<8||n>4u*1024u*1024u)return {};Bytes b(n);if(GetSystemFirmwareTable(rsmb,0,b.data(),n)!=n)return {};return parse_smbios(b);}
std::wstring bios_value(const Record* r,unsigned o,const wchar_t* fallback){auto v=r?r->text(o):unavailable;return v==unavailable?registry(bios_key,fallback):v;}
std::wstring acer_interface(){
 try{predator::ComSession c;Wmi w(L"ROOT\\WMI");predator::WmiObject o;
  BSTR cls=SysAllocString(L"AcerGamingFunction");if(!cls)return unavailable;
  const auto hr=w.services()->GetObject(cls,0,nullptr,o.GetAddressOf(),nullptr);SysFreeString(cls);predator::hr_check(hr,"Acer class");
  if(!o)return unavailable;predator::ComPtr<IWbemQualifierSet> qs;predator::hr_check(o->GetQualifierSet(qs.GetAddressOf()),"Acer qualifiers");
  VARIANT v;VariantInit(&v);auto status=qs->Get(L"Description",0,&v,nullptr);std::wstring desc;
  try{if(SUCCEEDED(status)&&v.vt==VT_BSTR&&v.bstrVal)desc=v.bstrVal;}catch(...){VariantClear(&v);throw;}VariantClear(&v);
  auto pos=desc.find(L"Version ");if(pos!=std::wstring::npos){pos+=8;auto end=desc.find_first_not_of(L"0123456789.",pos);if(end!=pos)return desc.substr(pos,end-pos);}
 }catch(...){}return unavailable;
}
Rows system_rows(){Rows r;auto s=smbios();auto b=s.first(0),sys=s.first(1),board=s.first(2);
 add(r,L"Fabricante",bios_value(sys,4,L"SystemManufacturer"));add(r,L"Modelo",bios_value(sys,5,L"SystemProductName"));
 add(r,L"Placa base",bios_value(board,5,L"BaseBoardProduct"));add(r,L"Fabricante de placa",bios_value(board,4,L"BaseBoardManufacturer"));
 add(r,L"Fabricante BIOS",bios_value(b,4,L"BIOSVendor"));add(r,L"Versión BIOS",bios_value(b,5,L"BIOSVersion"));add(r,L"Fecha BIOS",bios_value(b,8,L"BIOSReleaseDate"));
 add(r,L"Firmware EC",b?ec_version(*b):unavailable);add(r,L"SMBIOS",s.valid?version(s.major,s.minor):unavailable);
 add(r,L"Interfaz WMI Acer",acer_interface());
 FIRMWARE_TYPE f=FirmwareTypeUnknown;add(r,L"Modo de arranque",GetFirmwareType(&f)?(f==FirmwareTypeUefi?L"UEFI":f==FirmwareTypeBios?L"Legacy":unavailable):unavailable);
 DWORD secure=0,n=sizeof(secure);add(r,L"Secure Boot",RegGetValueW(HKEY_LOCAL_MACHINE,L"SYSTEM\\CurrentControlSet\\Control\\SecureBoot\\State",L"UEFISecureBootEnabled",RRF_RT_REG_DWORD,nullptr,&secure,&n)==ERROR_SUCCESS?(secure==1?L"Activado":secure==0?L"Desactivado":unavailable):unavailable);
 // OEM records are displayed as raw capabilities, not inferred functionality.
 if(auto a=s.first(0xac)){auto x=a->byte(4),y=a->byte(5);add(r,L"SMBIOS OEM gaming (0xAC)",x&&y?version(*x,*y):unavailable);for(std::size_t i=6;i+3<=a->data.size();i+=3){wchar_t label[40]{};swprintf_s(label,40,L"OEM gaming ID 0x%02X",unsigned(a->data[i]));wchar_t value[20]{};swprintf_s(value,20,L"0x%04X",a->word(i+1).value_or(0));add(r,label,value);}}
 if(auto a=s.first(0xaa))add(r,L"SMBIOS OEM teclas (0xAA)",a->data.size()>=14?std::to_wstring((a->data.size()-14)/4)+L" registros":unavailable);
 return r;
}
Rows cpu_rows(){Rows r;add(r,L"Procesador",registry(cpu_key,L"ProcessorNameString"));SYSTEM_INFO si{};GetNativeSystemInfo(&si);add(r,L"Arquitectura",si.wProcessorArchitecture==PROCESSOR_ARCHITECTURE_AMD64?L"x86-64":unavailable);
 auto s=smbios();const auto p=s.first(4);add(r,L"Frecuencia máx. declarada (SMBIOS)",p?qty(p->word(0x14).value_or(0),L" MHz"):unavailable);
 DWORD size=0;GetLogicalProcessorInformationEx(RelationAll,nullptr,&size);std::map<unsigned,unsigned> classes;std::array<std::uint64_t,4> cache{};unsigned cores=0;bool valid=false;
 if(size&&size<4u*1024u*1024u){Bytes buf(size);if(GetLogicalProcessorInformationEx(RelationAll,reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buf.data()),&size)){
  valid=true;for(std::size_t pos=0;pos<size;){if(size-pos<8){valid=false;break;}auto info=reinterpret_cast<const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(buf.data()+pos);if(info->Size<8||info->Size>size-pos){valid=false;break;}
   if(info->Relationship==RelationProcessorCore){++cores;++classes[info->Processor.EfficiencyClass];}else if(info->Relationship==RelationCache&&info->Cache.Level<cache.size())cache[info->Cache.Level]+=info->Cache.CacheSize;pos+=info->Size;}
 }}
 add(r,L"Núcleos físicos (Windows)",valid&&cores?std::to_wstring(cores):unavailable);auto logical=GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);add(r,L"Procesadores lógicos activos",logical?std::to_wstring(logical):unavailable);
 if(valid&&classes.size()==2){add(r,L"Núcleos de rendimiento (clase alta)",std::to_wstring(classes.rbegin()->second));add(r,L"Núcleos eficientes (clase baja)",std::to_wstring(classes.begin()->second));}else if(valid){for(auto& c:classes)add(r,L"Núcleos clase "+std::to_wstring(c.first),std::to_wstring(c.second));}
 for(unsigned i:{2u,3u})add(r,L"Caché L"+std::to_wstring(i)+L" total",valid&&cache[i]?decimal(double(cache[i])/1048576.0,L" MiB"):unavailable);
 add(r,L"Virtualización (Windows)",IsProcessorFeaturePresent(PF_VIRT_FIRMWARE_ENABLED)?L"Habilitada":L"No detectada");return r;
}
Rows ram_rows(){Rows r;ULONGLONG kb=0;add(r,L"Capacidad instalada",GetPhysicallyInstalledSystemMemory(&kb)?capacity(kb*1024):unavailable);auto s=smbios();unsigned count=0;for(auto& m:s.records)if(m.type()==17&&m.word(0x0c).value_or(0)!=0)++count;add(r,L"Módulos detectados (SMBIOS)",s.valid&&count?std::to_wstring(count):unavailable);
 unsigned index=0;for(auto& m:s.records){if(m.type()!=17||m.word(0x0c).value_or(0)==0)continue;auto prefix=L"Módulo "+std::to_wstring(++index)+L" · ";add(r,prefix+L"Ranura",m.text(0x10));add(r,prefix+L"Capacidad",capacity(memory_bytes(m)));add(r,prefix+L"Tipo",memory_type(m));add(r,prefix+L"Fabricante",m.text(0x17));add(r,prefix+L"Número de parte",m.text(0x1a));add(r,prefix+L"Velocidad nominal",qty(memory_speed(m,false).value_or(0),L" MT/s"));add(r,prefix+L"Velocidad configurada",qty(memory_speed(m,true).value_or(0),L" MT/s"));auto mv=m.word(0x26);add(r,prefix+L"Tensión configurada",mv&&*mv?decimal(double(*mv)/1000.0,L" V"):unavailable);}
 return r;
}
struct DeviceList{HDEVINFO h=INVALID_HANDLE_VALUE;~DeviceList(){if(h!=INVALID_HANDLE_VALUE)SetupDiDestroyDeviceInfoList(h);}};
struct RegKey{HKEY h=nullptr;~RegKey(){if(h&&h!=INVALID_HANDLE_VALUE)RegCloseKey(h);}};
std::wstring device_text(HDEVINFO h,SP_DEVINFO_DATA& d,DWORD prop){wchar_t b[512]{};DWORD type=0;if(!SetupDiGetDeviceRegistryPropertyW(h,&d,prop,&type,reinterpret_cast<PBYTE>(b),sizeof(b),nullptr)||(type!=REG_SZ&&type!=REG_MULTI_SZ))return unavailable;b[511]=0;return b[0]?b:unavailable;}
Rows gpu_rows(){Rows r;
 // Display-class PnP properties and cached driver registry only; no DXGI/NVML, sensors, or device opens.
 const GUID display={0x4d36e968,0xe325,0x11ce,{0xbf,0xc1,0x08,0x00,0x2b,0xe1,0x03,0x18}};DeviceList set;set.h=SetupDiGetClassDevsW(&display,nullptr,nullptr,DIGCF_PRESENT);
 if(set.h!=INVALID_HANDLE_VALUE){for(DWORD i=0;;++i){SP_DEVINFO_DATA d{};d.cbSize=sizeof(d);if(!SetupDiEnumDeviceInfo(set.h,i,&d))break;auto name=device_text(set.h,d,SPDRP_FRIENDLYNAME);if(name==unavailable)name=device_text(set.h,d,SPDRP_DEVICEDESC);auto id=device_text(set.h,d,SPDRP_HARDWAREID);auto prefix=L"GPU "+std::to_wstring(i+1)+L" · ";add(r,prefix+L"Adaptador",name);add(r,prefix+L"Fabricante",device_text(set.h,d,SPDRP_MFG));RegKey key;key.h=SetupDiOpenDevRegKey(set.h,&d,DICS_FLAG_GLOBAL,0,DIREG_DRV,KEY_READ);
  if(key.h&&key.h!=INVALID_HANDLE_VALUE){add(r,prefix+L"Controlador",reg(key.h,nullptr,L"DriverVersion"));
   // The NVIDIA/AMD QWORD cache is optional and not an authoritative live VRAM measurement.
   if(id.find(L"VEN_10DE")!=std::wstring::npos||id.find(L"VEN_1002")!=std::wstring::npos){ULONGLONG mem=0;DWORD n=sizeof(mem);add(r,prefix+L"VRAM (registro)",RegGetValueW(key.h,nullptr,L"HardwareInformation.qwMemorySize",RRF_RT_REG_QWORD,nullptr,&mem,&n)==ERROR_SUCCESS?capacity(mem):unavailable);}
   add(r,prefix+L"VBIOS (registro)",reg(key.h,nullptr,L"HardwareInformation.BiosString"));
  }else{add(r,prefix+L"Controlador",unavailable);add(r,prefix+L"VBIOS (registro)",unavailable);}
 }}
 if(r.empty())add(r,L"Adaptadores",unavailable);
 std::wstring mux=unavailable;try{predator::ComSession c;auto m=predator::read_mux().configured;switch(m){case predator::MuxMode::Optimus:mux=L"Optimus";break;case predator::MuxMode::Nvidia:mux=L"Solo NVIDIA";break;case predator::MuxMode::Automatic:mux=L"Automático";break;}}catch(...){}add(r,L"MUX configurado",mux);return r;
}
std::wstring bus(std::optional<std::uint64_t> n){if(!n)return unavailable;switch(*n){case 1:return L"SCSI";case 7:return L"USB";case 8:return L"RAID";case 10:return L"SAS";case 11:return L"SATA";case 12:return L"SD";case 13:return L"MMC";case 17:return L"NVMe";default:return L"Tipo "+std::to_wstring(*n);}}
Rows disk_rows(){Rows r;try{predator::ComSession c;Wmi w(L"ROOT\\Microsoft\\Windows\\Storage");auto disks=w.query(L"SELECT FriendlyName, Manufacturer, Size, FirmwareVersion, BusType, MediaType, HealthStatus FROM MSFT_PhysicalDisk");unsigned i=0;for(auto& d:disks){auto p=L"Disco "+std::to_wstring(++i)+L" · ";add(r,p+L"Modelo",text(d,L"FriendlyName"));add(r,p+L"Fabricante",text(d,L"Manufacturer"));add(r,p+L"Capacidad",capacity(number(d,L"Size")));add(r,p+L"Firmware",text(d,L"FirmwareVersion"));add(r,p+L"Interfaz",bus(number(d,L"BusType")));auto m=number(d,L"MediaType");add(r,p+L"Tipo",m&&*m==4?L"SSD":m&&*m==3?L"HDD":unavailable);auto h=number(d,L"HealthStatus");add(r,p+L"Salud (Windows)",h&&*h==0?L"Correcta":h&&*h==1?L"Advertencia":h&&*h==2?L"No saludable":unavailable);} }catch(...){}
 if(r.empty()){try{predator::ComSession c;Wmi w(L"ROOT\\CIMV2");unsigned i=0;for(auto& d:w.query(L"SELECT Model, Manufacturer, Size, FirmwareRevision, InterfaceType FROM Win32_DiskDrive")){auto p=L"Disco "+std::to_wstring(++i)+L" · ";add(r,p+L"Modelo",text(d,L"Model"));add(r,p+L"Fabricante",text(d,L"Manufacturer"));add(r,p+L"Capacidad",capacity(number(d,L"Size")));add(r,p+L"Firmware",text(d,L"FirmwareRevision"));add(r,p+L"Interfaz (Windows)",text(d,L"InterfaceType"));}}catch(...){}}
 if(r.empty())add(r,L"Almacenamiento",unavailable);return r;}
}
Rows collect(unsigned category){switch(category){case 0:return system_rows();case 1:return cpu_rows();case 2:return ram_rows();case 3:return gpu_rows();case 4:return disk_rows();default:return {{L"Información",unavailable}};}}
}
