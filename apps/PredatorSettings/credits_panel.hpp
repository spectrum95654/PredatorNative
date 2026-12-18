#pragma once
#include "dark_ui.hpp"
#include "predator_version.hpp"
#include <GDIPopup.hpp>
namespace credits_panel {
struct Panel {
 HFONT normal{},slogan{},disclaimer_font{};
 ~Panel(){for(auto f:{normal,slogan,disclaimer_font})if(f)DeleteObject(f);}
 static bool init(HWND h,RECT r,unsigned dpi,void* p) noexcept{auto& s=*static_cast<Panel*>(p);s.normal=gdi_engine::create_font(dpi,12);s.slogan=gdi_engine::create_font(dpi,14);s.disclaimer_font=gdi_engine::create_font(dpi,11);if(!s.normal||!s.slogan||!s.disclaimer_font)return false;gdi_engine::ActionPresentation ap;ap.glyph=gdi_engine::Action::Close;ap.show_text=false;auto close=gdi_engine::create_action_button(h,1,L"Cerrar",ap);if(!close)return false;int w=gdi_engine::scale(24,dpi);gdi_engine::place(close,r.right-w,r.top,w,w);return true;}
 static void paint(HDC dc,RECT r,unsigned dpi,const gdi_engine::Theme& t,void* p) noexcept{auto& s=*static_cast<Panel*>(p);gdi_engine::DrawContext c(dc,dpi,t);auto px=[dpi](int n){return gdi_engine::scale(n,dpi);};c.text({r.left+px(6),r.top,r.right-px(30),r.top+px(22)},L"PredatorNative v" PREDATOR_VERSION_W L" x64",s.normal,t.text);const int top=r.top+px(23),left=r.left+px(76),right=r.right-px(3);const COLORREF emblem_ink=dark_ui::dark_mode?RGB(255,255,255):RGB(0,0,0),emblem_paper=dark_ui::dark_mode?RGB(0,0,0):RGB(255,255,255);const int cx=r.left+px(35),cy=(top+r.bottom)/2,extent=px(64);gdi_engine::fill(dc,{cx-extent/2,cy-extent/2,cx-extent/2+extent,cy-extent/2+extent},emblem_paper);gdi_engine::draw_predator(dc,cx,cy,extent,gdi_engine::PredatorGlyph::ExtraEmblem,emblem_ink,emblem_paper);auto line=[&](const wchar_t* text,int y,int h,HFONT font,COLORREF ink){c.text({left,top+px(y),right,top+px(y+h)},text,font,ink,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS);};line(L"Control integral. Eficiencia nativa.",0,17,s.slogan,t.accent);line(L"Desarrollado por Abel Elias Ledo Amachi",17,15,s.normal,t.text);line(L"C++ nativo · Win32 · x64 · GDIEngine",32,15,s.normal,t.text);line(L"a.ledo.amachi@gmail.com",47,15,s.normal,t.text);line(L"Proyecto independiente, no afiliado a Acer.",62,14,s.disclaimer_font,t.muted);}
 static bool message(HWND h,UINT m,WPARAM w,LPARAM,LRESULT& out,void*) noexcept{if(m==WM_COMMAND&&LOWORD(w)==1&&HIWORD(w)==BN_CLICKED){SendMessageW(h,WM_CLOSE,0,0);out=0;return true;}return false;}
};
inline void show(HWND anchor){Panel p;gdi_engine::PopupPanelConfig c;c.title=L"Acerca de PredatorNative";c.width=373;c.height=114;c.context=&p;c.initialize=Panel::init;c.paint=Panel::paint;c.message=Panel::message;gdi_engine::show_popup_panel(anchor,c);}
}
