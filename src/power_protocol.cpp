#include "predator/power_protocol.hpp"
namespace predator {
Report ac_status_request(){Report r{};r[0]=0xa0;r[2]=0xa0;r[5]=3;return r;}
std::optional<uint8_t> parse_ac_status(const Report& r){if(r[0]!=0xa0||r[1]!=0||r[2]!=0xe0||r[3]!=0||r[4]!=0||r[5]!=3||r[6]!=0xff)return {};return r[7];}
PowerSource decode_ac_status(uint8_t v){switch(v){case 0:return PowerSource::BatteryOrUnrecognized;case 1:return PowerSource::ConventionalAc;case 4:return PowerSource::UsbPd;default:return PowerSource::Unknown;}}
const wchar_t* power_source_name(PowerSource v){switch(v){case PowerSource::BatteryOrUnrecognized:return L"Bateria o PD no reconocido";case PowerSource::ConventionalAc:return L"CA convencional";case PowerSource::UsbPd:return L"USB-C PD reconocido";default:return L"Desconocido";}}
}
