#pragma once
#include <windows.h>
#include <commctrl.h>
#include <array>
#include <string>
#include <optional>
#include <stdexcept>
#include "dark_ui.hpp"
#include "history_graph.hpp"
#include "cooling_model.hpp"
#include "settings_model.hpp"
#include "preferences_store.hpp"
#include "predator/fans.hpp"
#include "predator/sensors.hpp"
namespace cooling_panel {
inline constexpr int mode_id=710, cpu_id=720, gpu_id=721, cpu_edit_id=722,gpu_edit_id=723,auto_id=724,range_id=726;
struct Panel {
 HWND panel{},modes{},range{},history_hint{};temperature_history::History history;std::array<HWND,2> rpms{},sliders{},edits{},labels{},autos{},auto_labels{};
 int dpi=96;HFONT font{};bool shown=false,updating=false,blocked=true,thermal_view=false;std::optional<predator::FansState> state;unsigned cpu=100,gpu=100;predator::cooling::Preferences remembered{};
 int px(int n)const{return MulDiv(n,dpi,96);}
 HWND add(const wchar_t* cls,const wchar_t* txt,DWORD style,int x,int y,int w,int h,int id=0){auto c=dark_ui::create_control(0,cls,txt,WS_CHILD|WS_VISIBLE|WS_CLIPSIBLINGS|dark_ui::style_for(cls,style),px(x),px(y),px(w),px(h),panel,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);if(!c)throw std::runtime_error("Cooling control");SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);dark_ui::attach(c,cls,style);return c;}
 void draw_switch(const DRAWITEMSTRUCT& d){const int i=static_cast<int>(d.CtlID)-auto_id;dark_ui::toggle(d,state&&!(predator::cooling::manual_mask(state->behavior)&(1u<<i)));}
 int graph_top()const{return manual()?118:85;}
 void paint(HWND h){PAINTSTRUCT ps{};auto dc=BeginPaint(h,&ps);if(!thermal_view){for(int i=0;i<2;++i){int x=16+297*i;dark_ui::rounded(dc,{px(x),px(42),px(x+289),px(manual()?111:78)},px(8),dark_ui::bg,dark_ui::line);}history_graph::paint(dc,{px(16),px(graph_top()),px(602),px(height()-21)},font,history,dpi,42);}EndPaint(h,&ps);}
 void update_history_hint(){if(!history_hint)return;auto text=L"Historial de temperaturas · "+history_graph::range_label(history.range);wchar_t old[128]{};GetWindowTextW(history_hint,old,128);if(text!=old)SetWindowTextW(history_hint,text.c_str());}
 void redraw_history(){if(panel&&!thermal_view){RECT r{px(16),px(graph_top()),px(602),px(height()-21)};InvalidateRect(panel,&r,FALSE);}}
 void record(predator::SensorChannel channel,std::optional<uint16_t> v,uint64_t tick){int i=channel==predator::SensorChannel::CpuTemperature?0:channel==predator::SensorChannel::GpuTemperature?1:channel==predator::SensorChannel::SystemTemperature?2:-1;if(i>=0){history.add(static_cast<unsigned>(i),tick,v.value_or(0));redraw_history();}else if(channel==predator::SensorChannel::CpuRpm||channel==predator::SensorChannel::GpuRpm)set_rpm(channel==predator::SensorChannel::GpuRpm?1:0,v);}
 static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){if(msg==WM_NCCREATE){auto c=reinterpret_cast<CREATESTRUCTW*>(l);SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(c->lpCreateParams));}auto self=reinterpret_cast<Panel*>(GetWindowLongPtrW(h,GWLP_USERDATA));switch(msg){case WM_PAINT:if(self){self->paint(h);return 0;}break;case WM_ERASEBKGND:return dark_ui::erase(h,w);case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:case WM_CTLCOLORBTN:return dark_ui::colors(msg,w,l);case WM_DRAWITEM:if(self){auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(l);if(d.CtlID==range_id){history_graph::draw_menu_button(d);return TRUE;}if(d.CtlID>=auto_id&&d.CtlID<auto_id+2){self->draw_switch(d);return TRUE;}}break;case WM_COMMAND:if(self&&LOWORD(w)==range_id&&HIWORD(w)==BN_CLICKED){if(history_graph::show_menu(self->range,self->history)){self->update_history_hint();self->redraw_history();}return 0;}return SendMessageW(GetParent(h),msg,w,l);case WM_NOTIFY:case WM_HSCROLL:return SendMessageW(GetParent(h),msg,w,l);}return DefWindowProcW(h,msg,w,l);}
 void create(HWND p,HFONT f,HFONT values,HFONT help,int d,int top){font=f;dpi=d;WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);wc.hbrBackground=dark_ui::brush();wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.lpszClassName=L"PredatorSettings.CoolingPanel";if(!RegisterClassW(&wc))throw std::runtime_error("Cooling class");panel=CreateWindowExW(WS_EX_CONTROLPARENT,wc.lpszClassName,L"",WS_CHILD|WS_CLIPCHILDREN|WS_CLIPSIBLINGS,0,px(top),px(predator::settings::layout::width),px(height()),p,nullptr,wc.hInstance,this);if(!panel)throw std::runtime_error("Cooling panel");
 modes=add(WC_TABCONTROLW,L"",WS_TABSTOP|TCS_FIXEDWIDTH,16,0,586,34,mode_id);for(auto s:{L"Automático",L"Máximo",L"Personalizado",L"Térmico"}){TCITEMW item{};item.mask=TCIF_TEXT;item.pszText=const_cast<wchar_t*>(s);if(TabCtrl_InsertItem(modes,TabCtrl_GetItemCount(modes),&item)==-1)throw std::runtime_error("Cooling mode");}TabCtrl_SetItemSize(modes,px(145),px(30));TabCtrl_SetCurSel(modes,-1);dark_ui::cooling_tabs(modes);
 for(int i=0;i<2;++i){int x=26+297*i;add(L"STATIC",i?L"GPU":L"CPU",0,x,50,55,22);rpms[i]=add(L"STATIC",L"— RPM",SS_RIGHT,x+63,45,205,30);SendMessageW(rpms[i],WM_SETFONT,reinterpret_cast<WPARAM>(values),TRUE);
 sliders[i]=add(TRACKBAR_CLASSW,L"",TBS_NOTICKS|WS_TABSTOP,x,80,117,25,cpu_id+i);SendMessageW(sliders[i],TBM_SETRANGEMIN,FALSE,0);SendMessageW(sliders[i],TBM_SETRANGEMAX,TRUE,100);SendMessageW(sliders[i],TBM_SETPAGESIZE,0,1);edits[i]=add(L"EDIT",L"100",ES_NUMBER|ES_CENTER|WS_TABSTOP,x+120,80,42,27,cpu_edit_id+i);SendMessageW(edits[i],EM_SETLIMITTEXT,3,0);labels[i]=add(L"STATIC",L"%",0,x+165,85,15,19);auto_labels[i]=add(L"STATIC",L"AUTO",0,x+185,85,43,19);autos[i]=add(L"BUTTON",i?L"GPU automático":L"CPU automático",BS_OWNERDRAW|WS_TABSTOP,x+228,81,40,24,auto_id+i);}
 range=add(L"BUTTON",L"Intervalo del historial y cierre",BS_OWNERDRAW|WS_TABSTOP,564,85,38,29,range_id);
 history_hint=add(L"STATIC",L"Historial de temperaturas",0,16,height()-19,586,17);dark_ui::help_label(history_hint,help);sync();}
 bool manual()const{return state&&predator::cooling::mode(state->behavior)==predator::cooling::Mode::Manual;}
 bool manual_values()const{return manual()&&predator::cooling::percent(state->cpu_percent)&&predator::cooling::percent(state->gpu_percent);}
 bool channel_manual(int i)const{return manual_values()&&(predator::cooling::manual_mask(state->behavior)&(1u<<i));}
 static constexpr int mode_height=predator::settings::layout::thermal_mode_height;
 int height()const{return predator::settings::layout::cooling_height;}
 void set_thermal(bool on){if(!panel||thermal_view==on)return;thermal_view=on;for(HWND c=GetWindow(panel,GW_CHILD);c;c=GetWindow(c,GW_HWNDNEXT))if(c!=modes)ShowWindow(c,on?SW_HIDE:SW_SHOW);sync();}
 void select_mode(){auto m=state?predator::cooling::mode(state->behavior):std::nullopt;int i=thermal_view?3:m?static_cast<int>(*m):-1;if(TabCtrl_GetCurSel(modes)!=i)TabCtrl_SetCurSel(modes,i);}
 void show(bool b){if(b==shown)return;if(b){try{remembered=preferences_store::load().cooling;}catch(...){}}shown=b;if(panel){ShowWindow(panel,b?SW_SHOW:SW_HIDE);}}
 void enable(bool b){blocked=b;auto set_enabled=[](HWND h,bool v){if((IsWindowEnabled(h)!=FALSE)!=v)EnableWindow(h,v);};set_enabled(modes,thermal_view||!blocked);for(int i=0;i<2;++i){set_enabled(sliders[i],!blocked&&channel_manual(i));set_enabled(edits[i],!blocked&&channel_manual(i));set_enabled(autos[i],!blocked&&manual_values());}}
 void sync(){if(!panel)return;updating=true;RECT rc{};GetClientRect(panel,&rc);const int actual=thermal_view?mode_height:height();if(rc.bottom!=px(actual))SetWindowPos(panel,nullptr,0,0,px(predator::settings::layout::width),px(actual),SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);SetWindowPos(range,nullptr,px(564),px(graph_top()+2),px(38),px(29),SWP_NOZORDER|SWP_NOACTIVATE);update_history_hint();select_mode();for(int i=0;i<2;++i){const auto v=i?gpu:cpu;SendMessageW(sliders[i],TBM_SETPOS,TRUE,v);SetWindowTextW(edits[i],manual()&&!manual_values()?L"—":std::to_wstring(v).c_str());for(auto c:{labels[i],sliders[i],edits[i],autos[i],auto_labels[i]})ShowWindow(c,!thermal_view&&manual()?SW_SHOW:SW_HIDE);}enable(blocked);for(auto a:autos)InvalidateRect(a,nullptr,FALSE);InvalidateRect(panel,nullptr,TRUE);updating=false;}
 void observe(std::optional<predator::FansState> s,bool force=false){const bool same=(!s&&!state)||(s&&state&&s->behavior==state->behavior&&s->cpu_percent==state->cpu_percent&&s->gpu_percent==state->gpu_percent);if(same&&!force)return;state=s;if(s){if(predator::cooling::percent(s->cpu_percent))cpu=s->cpu_percent;if(predator::cooling::percent(s->gpu_percent))gpu=s->gpu_percent;}sync();}
 void accepted(predator::cooling::Request r){remembered=predator::cooling::remember(remembered,r);}
 void set_rpm(int i,std::optional<uint16_t> rpm){auto text=rpm?std::to_wstring(*rpm)+L" RPM":L"— RPM";wchar_t old[64]{};GetWindowTextW(rpms[i],old,64);if(text!=old)SetWindowTextW(rpms[i],text.c_str());}
 void clear_rpms(){set_rpm(0,{});set_rpm(1,{});}
 std::optional<predator::cooling::Request> request_mode(){if(updating||blocked||!shown||thermal_view)return {};int i=TabCtrl_GetCurSel(modes);if(i<0||i>2)return {};auto m=static_cast<predator::cooling::Mode>(i);if((!state||!predator::cooling::recognized(state->behavior))&&m!=predator::cooling::Mode::Auto){sync();return {};}if(state&&predator::cooling::mode(state->behavior)==m){sync();return {};}return request_for(m,state&&predator::cooling::recognized(state->behavior)?static_cast<unsigned>(state->behavior):0u);}
 predator::cooling::Request request_for(predator::cooling::Mode m,unsigned expected)const{return {m,remembered.cpu,remembered.gpu,-1,remembered.mask,expected};}
 std::optional<predator::cooling::Request> request_auto(int i){if(updating||blocked||!shown||!manual_values()||i<0||i>1)return {};auto mask=predator::cooling::manual_mask(state->behavior)^(1u<<i);return predator::cooling::Request{mask?predator::cooling::Mode::Manual:predator::cooling::Mode::Auto,(mask&1)&&!(predator::cooling::manual_mask(state->behavior)&1)?remembered.cpu:cpu,(mask&2)&&!(predator::cooling::manual_mask(state->behavior)&2)?remembered.gpu:gpu,-1,mask,state->behavior};}
 int index(HWND h)const{if(!h)return -1;for(int i=0;i<2;++i)if(h==edits[i])return i;return -1;}
 std::optional<predator::cooling::Request> request_speed(HWND h,bool edit,bool commit){if(updating||blocked||!shown||!manual_values())return {};int i=-1;for(int j=0;j<2;++j)if(h==(edit?edits[j]:sliders[j]))i=j;if(i<0||!channel_manual(i))return {};unsigned v=0;auto old=i?gpu:cpu;if(edit){wchar_t str[8]{};GetWindowTextW(h,str,8);if(!*str){sync();return {};}for(auto c=str;*c;++c){if(*c<L'0'||*c>L'9'){sync();return {};}v=v*10+(*c-L'0');}}else v=static_cast<unsigned>(SendMessageW(h,TBM_GETPOS,0,0));if(!predator::cooling::percent(v)){sync();return {};}if(!commit){SetWindowTextW(edits[i],std::to_wstring(v).c_str());return {};}if(v==old)return {};return predator::cooling::Request{predator::cooling::Mode::Manual,i?cpu:v,i?v:gpu,i,predator::cooling::manual_mask(state->behavior),state->behavior};}
};
}
