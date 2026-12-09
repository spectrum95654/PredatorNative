#include "predator/resources.hpp"
#include <stdexcept>
namespace predator {
std::filesystem::path osd_asset(const std::filesystem::path& root,OsdState s,unsigned dpi){return root/osd_size_folder(dpi)/osd_filename(s);}
std::vector<std::filesystem::path> missing_osd_assets(const std::filesystem::path& root){std::vector<std::filesystem::path> missing;for(unsigned dpi:{96u,120u,144u,192u,240u,288u,336u})for(unsigned i=0;i<13;++i){auto p=osd_asset(root,static_cast<OsdState>(i),dpi);if(!std::filesystem::is_regular_file(p))missing.push_back(p);}return missing;}
}

namespace predator {
const std::array<GraphicResource,33>& graphic_catalog() noexcept {
 static const std::array<GraphicResource,33> catalog{{
  {GraphicKind::ProfileIcon,L"02_Iconos_Perfiles/SVG_originales/ic_mode_balanced.svg"},
  {GraphicKind::ProfileIcon,L"02_Iconos_Perfiles/SVG_originales/ic_mode_default_hover.svg"},
  {GraphicKind::ProfileIcon,L"02_Iconos_Perfiles/SVG_originales/ic_mode_default_normal.svg"},
  {GraphicKind::ProfileIcon,L"02_Iconos_Perfiles/SVG_originales/ic_mode_default_select.svg"},
  {GraphicKind::ProfileIcon,L"02_Iconos_Perfiles/SVG_originales/ic_mode_eco.svg"},
  {GraphicKind::ProfileIcon,L"02_Iconos_Perfiles/SVG_originales/ic_mode_extreme_hover.svg"},
  {GraphicKind::ProfileIcon,L"02_Iconos_Perfiles/SVG_originales/ic_mode_extreme_normal.svg"},
  {GraphicKind::ProfileIcon,L"02_Iconos_Perfiles/SVG_originales/ic_mode_extreme_select.svg"},
  {GraphicKind::ProfileIcon,L"02_Iconos_Perfiles/SVG_originales/ic_mode_performance.svg"},
  {GraphicKind::ProfileIcon,L"02_Iconos_Perfiles/SVG_originales/ic_mode_quiet.svg"},
  {GraphicKind::ProfileIcon,L"02_Iconos_Perfiles/SVG_originales/ic_mode_quiet_hover.svg"},
  {GraphicKind::ProfileIcon,L"02_Iconos_Perfiles/SVG_originales/ic_mode_quiet_normal.svg"},
  {GraphicKind::ProfileIcon,L"02_Iconos_Perfiles/SVG_originales/ic_mode_quiet_select.svg"},
  {GraphicKind::ProfileIcon,L"02_Iconos_Perfiles/SVG_originales/ic_mode_turbo.svg"},
  {GraphicKind::ProfileIcon,L"02_Iconos_Perfiles/SVG_originales/ic_mode_turbo_hover.svg"},
  {GraphicKind::ProfileIcon,L"02_Iconos_Perfiles/SVG_originales/ic_mode_turbo_normal.svg"},
  {GraphicKind::ProfileIcon,L"02_Iconos_Perfiles/SVG_originales/ic_mode_turbo_select.svg"},
  {GraphicKind::ProfileIcon,L"02_Iconos_Perfiles/SVG_originales/mode_circlebg.svg"},
  {GraphicKind::ProfileIcon,L"02_Iconos_Perfiles/SVG_originales/mode_needle.svg"},
  {GraphicKind::Logo,L"03_Logotipos/home_appname.svg"},
  {GraphicKind::Logo,L"03_Logotipos/home_bglogo.svg"},
  {GraphicKind::Logo,L"03_Logotipos/home_headerlogo.svg"},
  {GraphicKind::Logo,L"03_Logotipos/setting_bootlogo_predator.png"},
  {GraphicKind::Logo,L"03_Logotipos/setting_bootlogo_predator@2x.png"},
  {GraphicKind::Logo,L"03_Logotipos/favicon.ico"},
  {GraphicKind::Logo,L"03_Logotipos/PredatorLogo.jpeg"},
  {GraphicKind::Logo,L"03_Logotipos/app.asar/dist/widgets/main/favicon.ico"},
  {GraphicKind::Logo,L"03_Logotipos/app.asar/dist/widgets/main/assets/aipurimize/ic_PSLogo_64.svg"},
  {GraphicKind::Logo,L"03_Logotipos/app.asar/dist/widgets/main/assets/aipurimize/ic_PSLogo_72.svg"},
  {GraphicKind::Logo,L"03_Logotipos/app.asar/dist/main/assets/image/tray.ico"},
  {GraphicKind::Logo,L"03_Logotipos/SenseOverlay/Resources/ico_48.ico"},
  {GraphicKind::Logo,L"03_Logotipos/SenseOverlay/Resources/ic_logo.ico"},
  {GraphicKind::Logo,L"03_Logotipos/SenseOverlay/Resources/trayicon.ico"},
 }};return catalog;
}
std::filesystem::path profile_icon(const std::filesystem::path& root,Profile p){
 static const wchar_t* names[]={L"ic_mode_turbo.svg",L"ic_mode_performance.svg",L"ic_mode_balanced.svg",L"ic_mode_quiet.svg",L"ic_mode_eco.svg"};
 auto i=static_cast<unsigned>(p);if(i>=5)throw std::invalid_argument("Profile icon");return root/L"02_Iconos_Perfiles/SVG_originales"/names[i];
}
std::vector<std::filesystem::path> missing_graphic_assets(const std::filesystem::path& root){std::vector<std::filesystem::path> missing;for(const auto& r:graphic_catalog()){auto p=root/r.relative_path;if(!std::filesystem::is_regular_file(p))missing.push_back(p);}return missing;}
}
