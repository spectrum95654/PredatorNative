#pragma once
#include <windows.h>
#include <commctrl.h>
#include <array>
#include <string>
#include <optional>
#include <stdexcept>
#include "dark_ui.hpp"
#include "cooling_model.hpp"
#include "predator/fans.hpp"
#include "predator/sensors.hpp"
namespace cooling_panel {
inline constexpr int mode_id=710, cpu_id=720, gpu_id=721, cpu_edit_id=722,gpu_edit_id=723;
struct Panel {
 HWND parent{},panel{},modes{};std::array<HWND,2> temps{},rpms{},sliders{},edits{},labels{};
 int dpi=96;HFONT font{};bool shown=false,updating=false,blocked=true;std::optional<predator::FansState> state;unsigned cpu=100,gpu=100;
 int px(int n)const{return MulDiv(n,dpi,96);}
 HWND add(const wchar_t* cls,const wchar_t* txt,DWORD style,int x,int y,int w,int h,int id=0){auto c=CreateWindowExW(0,cls,txt,WS_CHILD|WS_VISIBLE|dark_ui::style_for(cls,style),px(x),px(y),px(w),px(h),panel,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);if(!c)throw std::runtime_error("Cooling control");SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);dark_ui::attach(c,cls,style);return c;}
 static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){switch(msg){case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:case WM_CTLCOLORBTN:return dark_ui::colors(msg,w,l);case WM_COMMAND:case WM_NOTIFY:case WM_HSCROLL:return SendMessageW(GetParent(h),msg,w,l);}return DefWindowProcW(h,msg,w,l);}
 void create(HWND p,HFONT f,int d){parent=p;font=f;dpi=d;WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);wc.hbrBackground=dark_ui::brush();wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.lpszClassName=L"PredatorSettings.CoolingPanel";if(!RegisterClassW(&wc))throw std::runtime_error("Cooling class");panel=CreateWindowExW(WS_EX_CONTROLPARENT,wc.lpszClassName,L"",WS_CHILD|WS_CLIPCHILDREN,0,px(131),px(520),px(300),p,nullptr,wc.hInstance,nullptr);if(!panel)throw std::runtime_error("Cooling panel");
 add(L"STATIC",L"Modo de ventiladores",0,16,0,488,18);modes=add(WC_TABCONTROLW,L"",WS_TABSTOP|TCS_FIXEDWIDTH,16,21,488,34,mode_id);for(auto s:{L"Automático",L"Máximo",L"Personalizado"}){TCITEMW item{};item.mask=TCIF_TEXT;item.pszText=const_cast<wchar_t*>(s);if(TabCtrl_InsertItem(modes,TabCtrl_GetItemCount(modes),&item)==-1)throw std::runtime_error("Cooling mode");}TabCtrl_SetItemSize(modes,px(160),px(30));TabCtrl_SetCurSel(modes,-1);
 for(int i=0;i<2;++i){int x=16+246*i;add(L"STATIC",i?L"GPU":L"CPU",0,x,65,240,20);temps[i]=add(L"STATIC",L"Temperatura: —",0,x,91,240,21);rpms[i]=add(L"STATIC",L"Ventilador: —",0,x,117,240,21);labels[i]=add(L"STATIC",i?L"Ventilador GPU (50–100 %)":L"Ventilador CPU (50–100 %)",0,16,150+59*i,488,19);sliders[i]=add(TRACKBAR_CLASSW,L"",TBS_NOTICKS|WS_TABSTOP,16,172+59*i,430,27,cpu_id+i);SendMessageW(sliders[i],TBM_SETRANGEMIN,FALSE,50);SendMessageW(sliders[i],TBM_SETRANGEMAX,TRUE,100);SendMessageW(sliders[i],TBM_SETPAGESIZE,0,1);edits[i]=add(L"EDIT",L"100",ES_NUMBER|ES_CENTER|WS_TABSTOP,456,172+59*i,48,25,cpu_edit_id+i);SendMessageW(edits[i],EM_SETLIMITTEXT,3,0);}
 sync();}
 bool manual()const{return state&&state->behavior==0xc3;}
 bool manual_values()const{return manual()&&predator::cooling::percent(state->cpu_percent)&&predator::cooling::percent(state->gpu_percent);}
 int height()const{return manual()?278:153;}
 void show(bool b){shown=b;ShowWindow(panel,b?SW_SHOW:SW_HIDE);}
 void sync(){if(!panel)return;updating=true;auto m=state?predator::cooling::mode(state->behavior):std::nullopt;TabCtrl_SetCurSel(modes,m?static_cast<int>(*m):-1);InvalidateRect(modes,nullptr,FALSE);EnableWindow(modes,!blocked&&state&&predator::cooling::recognized(state->behavior));for(int i=0;i<2;++i){const auto v=i?gpu:cpu;SendMessageW(sliders[i],TBM_SETPOS,TRUE,v);SetWindowTextW(edits[i],manual()&&!manual_values()?L"—":std::to_wstring(v).c_str());for(auto c:{labels[i],sliders[i],edits[i]})ShowWindow(c,manual()?SW_SHOW:SW_HIDE);EnableWindow(sliders[i],!blocked&&manual_values());EnableWindow(edits[i],!blocked&&manual_values());}updating=false;}
 void observe(std::optional<predator::FansState> s){state=s;if(s){if(predator::cooling::percent(s->cpu_percent))cpu=s->cpu_percent;if(predator::cooling::percent(s->gpu_percent))gpu=s->gpu_percent;}sync();}
 void readings(const predator::Sensors& s){for(int i=0;i<2;++i){auto t=i?s.gpu_c:s.cpu_c;auto rpm=i?s.gpu_rpm:s.cpu_rpm;auto a=std::wstring(L"Temperatura: ")+(t?std::to_wstring(*t)+L" °C":L"—");auto b=std::wstring(L"Ventilador: ")+(rpm?std::to_wstring(*rpm)+L" RPM":L"—");SetWindowTextW(temps[i],a.c_str());SetWindowTextW(rpms[i],b.c_str());}}
 std::optional<predator::cooling::Request> request_mode(){if(updating||blocked||!shown||!state)return {};int i=TabCtrl_GetCurSel(modes);if(i<0||i>2)return {};auto m=static_cast<predator::cooling::Mode>(i);if(predator::cooling::mode(state->behavior)==m){sync();return {};}return predator::cooling::Request{m,cpu,gpu};}
 int index(HWND h)const{for(int i=0;i<2;++i)if(h==edits[i])return i;return -1;}
 std::optional<predator::cooling::Request> request_speed(HWND h,bool edit,bool commit){if(updating||blocked||!shown||!manual_values())return {};int i=-1;for(int j=0;j<2;++j)if(h==(edit?edits[j]:sliders[j]))i=j;if(i<0)return {};unsigned v=0;auto old=i?gpu:cpu;if(edit){wchar_t str[8]{};GetWindowTextW(h,str,8);if(!*str){sync();return {};}for(auto c=str;*c;++c){if(*c<L'0'||*c>L'9'){sync();return {};}v=v*10+(*c-L'0');}}else v=static_cast<unsigned>(SendMessageW(h,TBM_GETPOS,0,0));if(!predator::cooling::percent(v)){sync();return {};}if(!commit){SetWindowTextW(edits[i],std::to_wstring(v).c_str());return {};}if(v==old)return {};return predator::cooling::Request{predator::cooling::Mode::Manual,i?cpu:v,i?v:gpu,i};}
};
}
