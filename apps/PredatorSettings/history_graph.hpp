#pragma once
#include "temperature_history.hpp"
#include "dark_ui.hpp"
#include "preferences_store.hpp"
#include "ui_status.hpp"
#include <algorithm>
#include <string>
namespace history_graph {
inline constexpr COLORREF colors[]={RGB(190,91,37),RGB(42,117,189),RGB(39,149,107)};
inline void paint(HDC dc,RECT rc,HFONT font,const temperature_history::History& data,int dpi,int legend_reserved=0){
 auto px=[dpi](int n){return MulDiv(n,dpi,96);};int saved=SaveDC(dc);dark_ui::fill(dc,rc,dark_ui::bg);SelectObject(dc,font);SetBkMode(dc,TRANSPARENT);
 const int left=rc.left+px(40),right=rc.right-px(24),top=rc.top+px(35),bottom=rc.bottom-px(25);if(right<=left||bottom<=top){RestoreDC(dc,saved);return;}
 const auto now=GetTickCount64();const uint64_t span=uint64_t(data.range)*1000;const auto start=now>span?now-span:0;
 // Show measured temperatures, including values outside the usual operating range.
 unsigned low=20,high=100;for(auto& s:data.channels)for(size_t i=s.first_at_or_after(start);i<s.count;++i){auto p=s.at(i);if(p.value){low=(std::min)(low,p.value/10*10);high=(std::max)(high,(p.value+9)/10*10);}}
 auto y=[&](unsigned v){return bottom-MulDiv(static_cast<int>(v-low),bottom-top,static_cast<int>(high-low));};
 auto x=[&](uint64_t tick){return right-static_cast<int>((now-(std::min)(now,tick))*(right-left)/span);};
 auto pen=CreatePen(PS_SOLID,1,dark_ui::line);auto old=SelectObject(dc,pen);SetTextColor(dc,dark_ui::muted);
 const unsigned step=(std::max)(10u,((high-low+79)/80)*10);for(unsigned v=low;v<=high;v+=step){int yy=y(v);MoveToEx(dc,left,yy,nullptr);LineTo(dc,right,yy);auto t=std::to_wstring(v)+L"°";RECT label{rc.left,yy-px(9),left-px(4),yy+px(9)};DrawTextW(dc,t.c_str(),-1,&label,DT_RIGHT|DT_SINGLELINE|DT_VCENTER);}
 auto time_label=[&](unsigned seconds){if(!seconds)return std::wstring(L"Ahora");if(data.range<=60)return L"-"+std::to_wstring(seconds)+L"s";auto rem=seconds%60;return L"-"+std::to_wstring(seconds/60)+L":"+(rem<10?L"0":L"")+std::to_wstring(rem);};
 int divisions=10;for(int i=0;i<=10;++i){auto text=time_label(data.range*(10-i)/10);SIZE size{};GetTextExtentPoint32W(dc,text.c_str(),static_cast<int>(text.size()),&size);if(size.cx+px(4)>(right-left)/10){divisions=5;break;}}
 for(int i=0;i<=divisions;++i){int xx=left+MulDiv(i,right-left,divisions);MoveToEx(dc,xx,top,nullptr);LineTo(dc,xx,bottom);auto t=time_label(data.range*(divisions-i)/divisions);RECT label{xx-px(32),bottom+px(2),xx+px(32),rc.bottom};DrawTextW(dc,t.c_str(),-1,&label,DT_CENTER|DT_SINGLELINE);}
 SelectObject(dc,old);DeleteObject(pen);
 constexpr const wchar_t* names[]={L"CPU",L"GPU",L"Sistema"};
 for(unsigned c=0;c<3;++c){const auto& s=data.channels[c];auto v=s.count&&s.at(s.count-1).tick>=start?s.at(s.count-1).value:0;auto label=std::wstring(names[c])+L": "+(v?std::to_wstring(v)+L" °C":L"—");SetTextColor(dc,colors[c]);RECT lr{left+MulDiv(c,right-left-px(legend_reserved),3),rc.top+px(3),left+MulDiv(c+1,right-left-px(legend_reserved),3),top-px(4)};DrawTextW(dc,label.c_str(),-1,&lr,DT_CENTER|DT_SINGLELINE|DT_VCENTER);
  auto line=CreatePen(PS_SOLID,px(2),colors[c]);auto prev=SelectObject(dc,line);std::array<POINT,temperature_history::capacity> points;int n=0;auto flush=[&]{if(n>1)Polyline(dc,points.data(),n);else if(n==1)SetPixelV(dc,points[0].x,points[0].y,colors[c]);n=0;};// Preserve first/last and both extrema of each pixel bucket in chronological order.
  size_t first=0,last=0,lo=0,hi=0;int column=0;bool bucket=false;
  auto emit=[&]{if(!bucket)return;std::array<size_t,4> order{first,lo,hi,last};std::sort(order.begin(),order.end());size_t prior=static_cast<size_t>(-1);for(auto i:order){if(i==prior)continue;auto p=s.at(i);points[n++]={column,y(p.value)};prior=i;}bucket=false;};
  for(size_t i=s.first_at_or_after(start);i<s.count;++i){auto p=s.at(i);if(!p.value){emit();if(n)flush();continue;}int xx=x(p.tick);if(!bucket||xx!=column){emit();first=last=lo=hi=i;column=xx;bucket=true;}else{last=i;if(p.value<s.at(lo).value)lo=i;if(p.value>s.at(hi).value)hi=i;}}emit();if(n)flush();SelectObject(dc,prev);DeleteObject(line);
 }
 RestoreDC(dc,saved);
}
inline std::wstring range_label(unsigned seconds){if(seconds==30)return L"30 segundos";if(seconds==3600)return L"1 hora";return std::to_wstring(seconds/60)+L" min";}
inline void draw_menu_button(const DRAWITEMSTRUCT& d){auto r=d.rcItem;auto paper=(d.itemState&ODS_SELECTED)?RGB(231,242,251):dark_ui::tab;dark_ui::fill(d.hDC,r,dark_ui::bg);dark_ui::rounded(d.hDC,r,dark_ui::scale(d.hwndItem,7),paper,dark_ui::line);const int cx=(r.left+r.right)/2,cy=(r.top+r.bottom)/2;{dark_ui::IconCanvas c(d.hDC,cx-dark_ui::scale(d.hwndItem,5),cy,dark_ui::scale(d.hwndItem,18),dark_ui::fg,paper);c.circle(12,12,9);c.path({{12,6},{12,12},{16,15}});}{dark_ui::IconCanvas c(d.hDC,cx+dark_ui::scale(d.hwndItem,10),cy,dark_ui::scale(d.hwndItem,10),dark_ui::fg,paper);c.path({{4,8},{12,16},{20,8}});}if(d.itemState&ODS_FOCUS){InflateRect(&r,-2,-2);DrawFocusRect(d.hDC,&r);}}
inline bool show_menu(HWND button,temperature_history::History& data){
 auto menu=CreatePopupMenu();if(!menu)return false;
 for(size_t i=0;i<temperature_history::ranges.size();++i)AppendMenuW(menu,MF_STRING|(data.range==temperature_history::ranges[i]?MF_CHECKED:MF_UNCHECKED),i+1,range_label(temperature_history::ranges[i]).c_str());
 AppendMenuW(menu,MF_SEPARATOR,0,nullptr);AppendMenuW(menu,MF_STRING|(data.close_on_blur?MF_CHECKED:MF_UNCHECKED),100,L"Cerrar al perder el foco");RECT r{};GetWindowRect(button,&r);data.menu_open=true;auto cmd=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTALIGN|TPM_RIGHTBUTTON,r.right,r.bottom,0,GetAncestor(button,GA_ROOT),nullptr);data.menu_open=false;DestroyMenu(menu);
 if(cmd==100){try{preferences_store::save_cooling_close_on_blur(!data.close_on_blur);data.close_on_blur=!data.close_on_blur;}catch(...){ui_status::show(button,L"No se pudo guardar la preferencia de cierre");}return false;}
 if(cmd>=1&&cmd<=temperature_history::ranges.size()){auto v=temperature_history::ranges[cmd-1];if(data.range!=v){data.range=v;return true;}}return false;
}
}
