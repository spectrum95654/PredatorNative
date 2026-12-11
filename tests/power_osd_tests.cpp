#include "predator/power_protocol.hpp"
#include "predator/osd_protocol.hpp"
#include <stdexcept>
#include <set>
using namespace predator;
void verify(bool x){if(!x)throw std::runtime_error("test failed");}
int main(){auto q=ac_status_request();verify(q[0]==0xa0&&q[2]==0xa0&&q[5]==3);Report r{};r[0]=0xa0;r[2]=0xe0;r[5]=3;r[6]=0xff;for(auto v:{0,1,4,255}){r[7]=static_cast<uint8_t>(v);verify(parse_ac_status(r)==v);}r[6]=0;verify(!parse_ac_status(r));verify(decode_ac_status(0)==PowerSource::BatteryOrUnrecognized);verify(decode_ac_status(1)==PowerSource::ConventionalAc);verify(decode_ac_status(4)==PowerSource::UsbPd);verify(decode_ac_status(255)==PowerSource::Unknown);verify(profile_osd(Profile::Eco)==OsdState::Eco);}
