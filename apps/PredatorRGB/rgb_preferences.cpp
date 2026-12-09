#include "rgb_preferences.hpp"
#include <stdexcept>
namespace rgb {
Zones empty_zones(){Zones z{};for(unsigned i=0;i<6;++i)z[i].light={i<4?LedTarget::Keyboard:i==4?LedTarget::Button:LedTarget::Lid,i<4?1u<<i:1u,LedEffect::Static,50,0,0,{255,255,255}};return z;}
void validate_rgb(const HardwarePreferences& p){if(p.profile||p.fans||p.battery_limit||p.usb||p.overdrive||p.mux)throw std::invalid_argument("RGB preference file contains unrelated hardware settings");(void)encode_hardware_preferences(p);}
Zones expand(const HardwarePreferences& p){validate_rgb(p);auto z=empty_zones();for(auto& zone:z)for(const auto& l:p.lights)if(l.target==zone.light.target&&(l.mask&zone.light.mask)){auto mask=zone.light.mask;zone={true,l};zone.light.mask=mask;}return z;}
HardwarePreferences collect(const Zones& z,std::optional<unsigned> timeout){HardwarePreferences p;p.keyboard_timeout=timeout;auto expected=empty_zones();for(size_t i=0;i<z.size();++i){auto& a=z[i];if(!a.enabled)continue;if(a.light.target!=expected[i].light.target||a.light.mask!=expected[i].light.mask)throw std::invalid_argument("Unexpected RGB zone");auto r=led_effect(a.light);bool merged=false;for(auto& l:p.lights){auto other=led_effect(l);bool same=true;for(size_t j=0;j<9;++j)if(r[j]!=other[j])same=false;if(same){l.mask|=a.light.mask;merged=true;break;}}if(!merged)p.lights.push_back(a.light);}validate_rgb(p);return p;}
}
