#pragma once
#include "temperature_history.hpp"
#include "dark_ui.hpp"
#include "preferences_store.hpp"
#include "ui_status.hpp"
#include <GDIChart.hpp>
#include <GDICurve.hpp>
namespace history_graph {
inline void paint(HDC dc,RECT rc,HFONT font,const temperature_history::History& data,int dpi,int=0){
 auto theme=dark_ui::theme;theme.surface=theme.background;gdi_engine::temperature_chart(dc,rc,dpi,font,theme,data,GetTickCount64());
}
// The two existing engine renderers reserve different axis/legend margins.
// Adapt only the thermal-history bounds; keep the original renderers and hit testing.
inline void paint_thermal(HDC dc,RECT bounds,HFONT font,const temperature_history::History& data,int dpi){
 const auto plot=gdi_engine::thermal_plot(bounds,dpi);
 auto px=[dpi](int n){return MulDiv(n,dpi,96);};
 RECT aligned{plot.left-px(40),plot.top-px(35),plot.right+px(24),plot.bottom+px(25)};
 // Clip the slightly larger adapted right/bottom bounds to the graph window.
 const int saved=SaveDC(dc);if(!saved)return;
 IntersectClipRect(dc,bounds.left,bounds.top,bounds.right,bounds.bottom);
 gdi_engine::fill(dc,bounds,dark_ui::theme.background);
 paint(dc,aligned,font,data,dpi);RestoreDC(dc,saved);
}
inline std::wstring range_label(unsigned seconds){if(seconds==30)return L"30 segundos";if(seconds==3600)return L"1 hora";return std::to_wstring(seconds/60)+L" min";}
inline void draw_menu_button(const DRAWITEMSTRUCT& d){gdi_engine::draw_history_menu_button(d);}
inline bool show_menu(HWND button,temperature_history::History& data){
 data.menu_open=true;const auto result=gdi_engine::history_menu(button,data.range,data.close_on_blur);data.menu_open=false;
 if(result==-1){try{preferences_store::save_cooling_close_on_blur(!data.close_on_blur);data.close_on_blur=!data.close_on_blur;}catch(...){ui_status::show(button,L"No se pudo guardar la preferencia de cierre");}return false;}
 if(result>0&&static_cast<unsigned>(result)!=data.range){data.range=static_cast<unsigned>(result);return true;}return false;
}
}
