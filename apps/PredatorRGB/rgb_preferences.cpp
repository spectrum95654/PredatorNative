#include "rgb_preferences.hpp"
#include <stdexcept>
namespace rgb {
std::optional<LedColor> parse_hex_color(std::wstring_view text) noexcept {
 if(text.size()!=6)return {};
 unsigned value=0;
 for(wchar_t c:text){unsigned digit;
  if(c>=L'0'&&c<=L'9')digit=static_cast<unsigned>(c-L'0');
  else if(c>=L'A'&&c<=L'F')digit=static_cast<unsigned>(c-L'A'+10);
  else if(c>=L'a'&&c<=L'f')digit=static_cast<unsigned>(c-L'a'+10);
  else return {};
  value=(value<<4)|digit;
 }
 return LedColor{static_cast<std::uint8_t>(value>>16),static_cast<std::uint8_t>(value>>8),static_cast<std::uint8_t>(value)};
}
std::optional<unsigned> parse_slider_value(std::wstring_view text,unsigned lo,unsigned hi) noexcept {
 if(text.empty()||text.size()>3||lo>hi)return {};
 unsigned value=0;for(wchar_t c:text){if(c<L'0'||c>L'9')return {};value=value*10+static_cast<unsigned>(c-L'0');}
 if(value<lo||value>hi)return {};return value;
}
unsigned editor_brightness(const HardwarePreferences& p,const LedSettings& l) noexcept {return l.effect==LedEffect::OperatingMode?p.rgb_brightness[target_index(l.target)].value_or(50u):l.brightness;}
Zones empty_zones(){Zones z{};for(unsigned i=0;i<6;++i)z[i].light={i<4?LedTarget::Keyboard:i==4?LedTarget::Button:LedTarget::Lid,i<4?1u<<i:1u,LedEffect::Static,i==4?100u:50u,0,0,{255,255,255}};return z;}
void validate_rgb(const HardwarePreferences& p){if(p.profile||p.fans||p.battery_limit||p.usb||p.overdrive||p.mux)throw std::invalid_argument("RGB preference file contains unrelated hardware settings");(void)encode_hardware_preferences(p);}
Zones expand(const HardwarePreferences& p){validate_rgb(p);auto z=empty_zones();for(auto& zone:z)for(const auto& l:p.lights)if(l.target==zone.light.target&&(l.mask&zone.light.mask)){auto mask=zone.light.mask;zone={true,l};zone.light.mask=mask;if(!has_direction(zone.light.effect))zone.light.direction=0;}return z;}
// Old files may contain split effects. Only an identical full-keyboard effect is safe to restore.
HardwarePreferences canonical_rgb(const HardwarePreferences& p){
 validate_rgb(p); auto normalized=p; for(auto& l:normalized.lights){if(!has_direction(l.effect))l.direction=0;}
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
// Merge one device without normalizing or rewriting other devices or the timer.
HardwarePreferences replace_target(const HardwarePreferences& saved,const HardwarePreferences& desired,LedTarget target){
 validate_rgb(saved);auto next=canonical_rgb(desired);auto out=saved;out.lights.clear();
 for(const auto& l:saved.lights)if(l.target!=target)out.lights.push_back(l);
 for(const auto& l:next.lights){if(l.target!=target)throw std::invalid_argument("Unexpected RGB target");out.lights.push_back(l);}
 for(size_t i=0;i<next.rgb_brightness.size();++i)if(i!=target_index(target)&&next.rgb_brightness[i])throw std::invalid_argument("Unexpected RGB brightness target");
 out.rgb_brightness[target_index(target)]=next.rgb_brightness[target_index(target)];
 validate_rgb(out);return out;
}
bool same_target(const HardwarePreferences& saved,const HardwarePreferences& desired,LedTarget target){
 validate_rgb(saved);auto next=canonical_rgb(desired);HardwarePreferences previous;for(const auto& l:saved.lights)if(l.target==target)previous.lights.push_back(l);
 previous.rgb_brightness[target_index(target)]=saved.rgb_brightness[target_index(target)];
 try{previous=canonical_rgb(previous);}catch(const std::invalid_argument&){return false;}
 // Compare expanded masks so equivalent grouped and individual static commands match.
 auto a=expand(previous),b=expand(next);for(size_t i=0;i<a.size();++i){if(a[i].light.target!=target){if(b[i].enabled)throw std::invalid_argument("Unexpected RGB target");continue;}if(a[i].enabled!=b[i].enabled)return false;if(a[i].enabled&&(led_effect(a[i].light)!=led_effect(b[i].light)||editor_brightness(previous,a[i].light)!=editor_brightness(next,b[i].light)))return false;}return true;
}
HardwarePreferences load_rgb_preferences(const std::filesystem::path& path){
 auto p=load_hardware_preferences(path);validate_rgb(p);p.keyboard_timeout.reset();return p;
}
bool save_rgb_on_close(const std::filesystem::path& path,const HardwarePreferences& initial,const HardwarePreferences& applied){
 validate_rgb(initial);validate_rgb(applied);
 auto before=initial, after=applied;before.keyboard_timeout.reset();after.keyboard_timeout.reset();
 if(encode_hardware_preferences(before)==encode_hardware_preferences(after))return false;
 bool changed=false;
 for(auto target:{LedTarget::Keyboard,LedTarget::Button,LedTarget::Lid}){
  HardwarePreferences a,b;
  for(const auto& l:before.lights)if(l.target==target)a.lights.push_back(l);
  for(const auto& l:after.lights)if(l.target==target)b.lights.push_back(l);
  a.rgb_brightness[target_index(target)]=before.rgb_brightness[target_index(target)];
  b.rgb_brightness[target_index(target)]=after.rgb_brightness[target_index(target)];
  if(encode_hardware_preferences(a)==encode_hardware_preferences(b))continue;
  try{if(!same_target(a,b,target))changed=true;}catch(const std::invalid_argument&){changed=true;}
 }
 if(!changed)return false;
 if(!path.parent_path().empty())std::filesystem::create_directories(path.parent_path());
 save_hardware_preferences(path,after);return true;
}

}
