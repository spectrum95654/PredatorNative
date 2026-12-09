#include "rgb_preferences.hpp"
#include <stdexcept>
namespace rgb {
Zones empty_zones(){Zones z{};for(unsigned i=0;i<6;++i)z[i].light={i<4?LedTarget::Keyboard:i==4?LedTarget::Button:LedTarget::Lid,i<4?1u<<i:1u,LedEffect::Static,i==4?100u:50u,0,0,{255,255,255}};return z;}
void validate_rgb(const HardwarePreferences& p){if(p.profile||p.fans||p.battery_limit||p.usb||p.overdrive||p.mux)throw std::invalid_argument("RGB preference file contains unrelated hardware settings");(void)encode_hardware_preferences(p);}
Zones expand(const HardwarePreferences& p){validate_rgb(p);auto z=empty_zones();for(auto& zone:z)for(const auto& l:p.lights)if(l.target==zone.light.target&&(l.mask&zone.light.mask)){auto mask=zone.light.mask;zone={true,l};zone.light.mask=mask;if(!has_direction(zone.light.effect))zone.light.direction=0;if(zone.light.target==LedTarget::Button)zone.light.brightness=button_brightness(zone.light.effect);}return z;}
// Old files may contain split effects. Only an identical full-keyboard effect is safe to restore.
HardwarePreferences canonical_rgb(const HardwarePreferences& p){
 validate_rgb(p); auto normalized=p; for(auto& l:normalized.lights){if(!has_direction(l.effect))l.direction=0;if(l.target==LedTarget::Button)l.brightness=button_brightness(l.effect);}
 auto out=normalized; out.lights.clear();
 bool dynamic=false; for(const auto& l:normalized.lights)if(l.target==LedTarget::Keyboard&&l.effect!=LedEffect::Static)dynamic=true;
 if(!dynamic)return normalized;
 std::optional<LedSettings> global; unsigned mask=0;
 for(const auto& l:normalized.lights){if(l.target!=LedTarget::Keyboard){out.lights.push_back(l);continue;}
  if(l.effect==LedEffect::Static)throw std::invalid_argument("Mixed static/dynamic keyboard; edit and save a global effect");
  auto g=l;g.mask=15;
  if(global&&led_effect(*global)!=led_effect(g))throw std::invalid_argument("Different keyboard effects; edit and save a global effect");
  global=g;mask|=l.mask;
 }
 if(mask!=15||!global)throw std::invalid_argument("Partial dynamic keyboard; edit and save a global effect");
 out.lights.insert(out.lights.begin(),*global);return out;
}
HardwarePreferences collect(const Zones& z,std::optional<unsigned> timeout){HardwarePreferences p;p.keyboard_timeout=timeout;auto expected=empty_zones();for(size_t i=0;i<z.size();++i){auto& a=z[i];if(!a.enabled)continue;if(a.light.target!=expected[i].light.target||a.light.mask!=expected[i].light.mask)throw std::invalid_argument("Unexpected RGB zone");auto light=a.light;if(!has_direction(light.effect))light.direction=0;auto r=led_effect(light);bool merged=false;for(auto& l:p.lights){auto other=led_effect(l);bool same=true;for(size_t j=0;j<9;++j)if(r[j]!=other[j])same=false;if(same){l.mask|=a.light.mask;merged=true;break;}}if(!merged)p.lights.push_back(light);}return canonical_rgb(p);}
}
