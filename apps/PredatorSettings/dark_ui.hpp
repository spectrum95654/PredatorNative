#pragma once
// Compatibility layer for existing PredatorNative HWNDs, not an independent renderer.
#include <windows.h>
#include <commctrl.h>
#include <windowsx.h>
#include <GDIUI.hpp>
#include <GDITheme.hpp>
#include <GDIControls.hpp>
#include <GDIDropdown.hpp>
#include <GDIWidgets.hpp>
#include <GDIInput.hpp>
#include <GDIAction.hpp>
#include <GDIPredator.hpp>
#include <GDIRoundedCheckbox.hpp>
#include <array>
#include <algorithm>
#include <string>
namespace dark_ui {
using namespace gdi_engine;
// The original PredatorNative light canvas is white. Use the engine's
// shared light canvas and keep every other desktop theme color unchanged.
constexpr Theme application_theme(bool dark) noexcept {
 auto t=window_theme(dark);
 if(!dark)t.background=light_theme().background;
 return t;
}
static_assert(application_theme(false).background==RGB(255,255,255));
static_assert(application_theme(true).background==window_theme(true).background);
inline auto theme=application_theme(false);
inline COLORREF bg=theme.background,field=theme.background,tab=theme.surface,line=theme.border,fg=theme.text,muted=theme.muted,disabled=RGB(170,170,170),blue=theme.accent,outline=theme.accent,white=RGB(255,255,255);
inline constexpr int text_px=12,help_px=12,value_px=22,battery_px=20;
inline HFONT make_font(int dpi,int size,int=FW_NORMAL){return create_font(dpi,size);}
inline int scale(HWND h,int n){return gdi_engine::scale(n,window_dpi(h));}
inline bool dark_mode=false;
inline void set_theme(bool dark){dark_mode=dark;theme=application_theme(dark);bg=theme.background;field=theme.surface;tab=theme.surface;line=theme.border;fg=theme.text;muted=theme.muted;disabled=theme.muted;blue=theme.accent;outline=theme.accent;white=theme.surface;}
inline HBRUSH brush(){static HBRUSH light=CreateSolidBrush(application_theme(false).background),dark=CreateSolidBrush(application_theme(true).background);return dark_mode?dark:light;}
inline LRESULT erase(HWND h,WPARAM w){RECT r{};GetClientRect(h,&r);gdi_engine::fill(reinterpret_cast<HDC>(w),r,bg);return 1;}
inline HBRUSH field_brush(){return brush();}
inline void fill(HDC dc,RECT r,COLORREF c){gdi_engine::fill(dc,r,c);}
inline void rounded(HDC dc,RECT r,int diameter,COLORREF color,COLORREF border){paint_rounded_frame(dc,r,(std::max)(1,diameter/2),bg,color,border);}
inline void toggle(const DRAWITEMSTRUCT& d,bool on,bool known=true){
 const auto t=control_theme_for_window(d.hwndItem);DrawContext c(d.hDC,window_dpi(d.hwndItem),t);c.background(d.rcItem);if(!known)return;
 c.toggle(d.rcItem,on,!(d.itemState&ODS_DISABLED)&&IsWindowEnabled(d.hwndItem));
 if(keyboard_focus_visible(d))paint_focus_outline(d.hDC,d.rcItem,window_dpi(d.hwndItem),t.accent);
}
inline void text_font(HDC dc,HFONT font,const wchar_t* s,RECT r,UINT flags,COLORREF color=fg){DrawContext(dc,96,theme).text(r,s,font,color,flags|DT_NOPREFIX);}
inline void label(HDC dc,HWND h,const wchar_t* s,RECT r,UINT flags,COLORREF color=fg){DrawContext(dc,window_dpi(h),theme_for_window(h)).text(r,s,reinterpret_cast<HFONT>(SendMessageW(h,WM_GETFONT,0,0)),color,flags|DT_NOPREFIX);}
inline LRESULT colors(UINT msg,WPARAM w,LPARAM l){auto dc=reinterpret_cast<HDC>(w);auto h=reinterpret_cast<HWND>(l);auto t=control_theme_for_window(h);SetTextColor(dc,IsWindowEnabled(h)?t.text:t.muted);SetBkColor(dc,t.background);SetBkMode(dc,msg==WM_CTLCOLOREDIT?OPAQUE:TRANSPARENT);return reinterpret_cast<LRESULT>(brush());}
using PG=PredatorGlyph;
enum class ActionIcon:unsigned {Save=1,Reset,Check,Battery,Stop,Cancel,Export,Import,Repeat,Gear,Info,Play};
template<PG glyph> inline void icon_painter(HDC dc,RECT r,COLORREF ink,COLORREF paper) noexcept{draw_predator(dc,(r.left+r.right)/2,(r.top+r.bottom)/2,(std::min)(r.right-r.left,r.bottom-r.top),glyph,ink,paper);}
inline void play_painter(HDC dc,RECT r,COLORREF ink,COLORREF paper) noexcept{gdi_engine::GlyphCanvas g(dc,(r.left+r.right)/2,(r.top+r.bottom)/2,r.right-r.left,ink,paper);g.path({{7,4},{20,12},{7,20},{7,4}});}
inline ActionIconPainter action_painter(ActionIcon icon){switch(icon){
 case ActionIcon::Save:return icon_painter<PG::ActionSave>;case ActionIcon::Reset:return icon_painter<PG::ActionReset>;case ActionIcon::Check:return icon_painter<PG::ActionCheck>;case ActionIcon::Battery:return icon_painter<PG::ActionBattery>;case ActionIcon::Stop:return icon_painter<PG::ActionStop>;case ActionIcon::Cancel:return icon_painter<PG::ActionCancel>;case ActionIcon::Export:return icon_painter<PG::ActionExport>;case ActionIcon::Import:return icon_painter<PG::ActionImport>;case ActionIcon::Repeat:return icon_painter<PG::ActionRepeat>;case ActionIcon::Gear:return icon_painter<PG::ActionGear>;case ActionIcon::Info:return icon_painter<PG::ActionInfo>;case ActionIcon::Play:return play_painter;}return nullptr;}
inline LRESULT CALLBACK action_proc(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR data){
 if(m==WM_NCDESTROY){RemoveWindowSubclass(h,action_proc,id);return DefSubclassProc(h,m,w,l);}
 if(m==WM_ERASEBKGND)return 1;
 if(m==WM_PAINT||m==WM_PRINTCLIENT){PAINTSTRUCT ps{};HDC dc=m==WM_PAINT?BeginPaint(h,&ps):reinterpret_cast<HDC>(w);DRAWITEMSTRUCT d{};d.hwndItem=h;d.hDC=dc;GetClientRect(h,&d.rcItem);d.itemState=(!IsWindowEnabled(h)?ODS_DISABLED:0)|(GetFocus()==h?ODS_FOCUS:0)|((SendMessageW(h,BM_GETSTATE,0,0)&BST_PUSHED)?ODS_SELECTED:0);
 ActionPresentation pr{};pr.painter=action_painter(static_cast<ActionIcon>(data));pr.show_icon=data!=0;pr.show_text=true;
 auto render=[&](HDC target){d.hDC=target;paint_action_button(d,theme_for_window(h),reinterpret_cast<HFONT>(SendMessageW(h,WM_GETFONT,0,0)),pr);};if(m==WM_PAINT){paint_frame(h,dc,render);EndPaint(h,&ps);}else render(dc);return 0;}
 auto result=DefSubclassProc(h,m,w,l);switch(m){case WM_SETTEXT:case WM_SETFONT:case WM_ENABLE:case WM_SETFOCUS:case WM_KILLFOCUS:case BM_SETSTATE:case WM_LBUTTONUP:case WM_LBUTTONDOWN:InvalidateRect(h,nullptr,FALSE);break;}return result;
}
inline void action_button(HWND h,ActionIcon icon){track_action_hover(h);SetWindowSubclass(h,action_proc,77,static_cast<DWORD_PTR>(icon));InvalidateRect(h,nullptr,FALSE);}
enum Kind:UINT_PTR {Text=6};
inline LRESULT CALLBACK paint(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR kind,DWORD_PTR data){
 if(m==WM_NCDESTROY){RemoveWindowSubclass(h,paint,kind);return DefSubclassProc(h,m,w,l);}
 if(m==WM_ERASEBKGND)return 1;
 if(m==WM_PAINT||m==WM_PRINTCLIENT){PAINTSTRUCT ps{};auto dc=m==WM_PAINT?BeginPaint(h,&ps):reinterpret_cast<HDC>(w);RECT r{};GetClientRect(h,&r);auto t=control_theme_for_window(h);fill(dc,r,t.background);wchar_t s[256]{};GetWindowTextW(h,s,256);auto ink=IsWindowEnabled(h)?(data==1?t.muted:t.text):t.muted;
 if(data>=2&&data<=5){int n=scale(h,16);draw_predator(dc,r.left+n/2,(r.top+r.bottom)/2,n,static_cast<PG>(static_cast<unsigned>(PG::RgbLabelEffects)+data-2),ink,t.background);r.left+=n+scale(h,5);}
 auto style=GetWindowLongPtrW(h,GWL_STYLE)&SS_TYPEMASK;label(dc,h,s,r,(style==SS_CENTER?DT_CENTER:style==SS_RIGHT?DT_RIGHT:DT_LEFT)|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS,ink);if(m==WM_PAINT)EndPaint(h,&ps);return 0;}
 return DefSubclassProc(h,m,w,l);
}
inline DWORD style_for(const wchar_t*,DWORD style){return style;}
inline HWND create_control(DWORD ex,const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int w,int h,HWND parent,HMENU menu,HINSTANCE instance,void* data){
 const int id=static_cast<int>(reinterpret_cast<INT_PTR>(menu));HWND control{};
 if(lstrcmpiW(cls,L"COMBOBOX")==0){
  int unique=id;if(!unique){unique=30000;while(GetDlgItem(parent,unique))++unique;}
  control=create_rounded_dropdown(parent,unique,theme,style);h=std::min(h,scale(parent,30));
 }else if(lstrcmpiW(cls,TRACKBAR_CLASSW)==0){control=create_slider(parent,id,0,100,0);}
 else if(lstrcmpiW(cls,WC_TABCONTROLW)==0){const wchar_t* empty[]={L""};control=create_tabs(parent,id,empty,1);if(control)TabCtrl_DeleteAllItems(control);}
 else return CreateWindowExW(ex,cls,text,style,x,y,w,h,parent,menu,instance,data);
 if(control){place(control,x,y,w,h);if(!(style&WS_VISIBLE))ShowWindow(control,SW_HIDE);if(style&WS_DISABLED)EnableWindow(control,FALSE);}return control;
}
inline void attach(HWND h,const wchar_t* cls,DWORD style){
 if(lstrcmpiW(cls,L"BUTTON")==0){if((style&BS_TYPEMASK)==BS_AUTOCHECKBOX)gdi_engine::rounded_checkbox::attach(h);else if((style&BS_TYPEMASK)==BS_OWNERDRAW)track_action_hover(h);else if((style&BS_TYPEMASK)==BS_PUSHBUTTON||(style&BS_TYPEMASK)==BS_DEFPUSHBUTTON)action_button(h,static_cast<ActionIcon>(0));}
 else if(lstrcmpiW(cls,L"EDIT")==0)style_input(h);
}
inline void help_label(HWND h,HFONT font){SendMessageW(h,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);SetWindowSubclass(h,paint,Text,1);InvalidateRect(h,nullptr,FALSE);}
inline void rgb_tabs(HWND h){set_tab_layout(h,false,30);set_tab_icon(h,0,icon_painter<PG::RgbDeviceKeyboard>);set_tab_icon(h,1,icon_painter<PG::RgbDeviceModeButton>);set_tab_icon(h,2,icon_painter<PG::RgbDeviceLid>);}
inline void cooling_tabs(HWND h){set_tab_layout(h,false,30);set_tab_icon(h,0,icon_painter<PG::CoolingAuto>);set_tab_icon(h,1,icon_painter<PG::RgbLabelSpeed>);set_tab_icon(h,2,icon_painter<PG::CoolingManual>);set_tab_icon(h,3,icon_painter<PG::CoolingThermal>);}
}
