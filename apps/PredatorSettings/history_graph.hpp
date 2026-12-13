#pragma once
#include "temperature_history.hpp"
#include "dark_ui.hpp"
#include <algorithm>
#include <string>
namespace history_graph {
inline constexpr COLORREF colors[]={RGB(190,91,37),RGB(42,117,189),RGB(39,149,107)};
inline void paint(HDC dc,RECT rc,HFONT font,const temperature_history::History& data,int dpi){
 auto px=[dpi](int n){return MulDiv(n,dpi,96);};int saved=SaveDC(dc);dark_ui::fill(dc,rc,dark_ui::bg);SelectObject(dc,font);SetBkMode(dc,TRANSPARENT);
 const int left=rc.left+px(40),right=rc.right-px(24),top=rc.top+px(35),bottom=rc.bottom-px(25);if(right<=left||bottom<=top){RestoreDC(dc,saved);return;}
 const auto now=GetTickCount64();const uint64_t span=uint64_t(data.range)*60000;const auto start=now>span?now-span:0;
 // Show measured temperatures, including values outside the usual operating range.
 unsigned low=20,high=100;for(auto& s:data.channels)for(size_t i=0;i<s.count;++i){auto p=s.at(i);if(p.tick>=start&&p.value){low=(std::min)(low,p.value/10*10);high=(std::max)(high,(p.value+9)/10*10);}}
 auto y=[&](unsigned v){return bottom-MulDiv(static_cast<int>(v-low),bottom-top,static_cast<int>(high-low));};
 auto x=[&](uint64_t tick){return right-static_cast<int>((now-(std::min)(now,tick))*(right-left)/span);};
 auto pen=CreatePen(PS_SOLID,1,dark_ui::line);auto old=SelectObject(dc,pen);SetTextColor(dc,dark_ui::muted);
 const unsigned step=(std::max)(10u,((high-low+79)/80)*10);for(unsigned v=low;v<=high;v+=step){int yy=y(v);MoveToEx(dc,left,yy,nullptr);LineTo(dc,right,yy);auto t=std::to_wstring(v)+L"°";RECT label{rc.left,yy-px(9),left-px(4),yy+px(9)};DrawTextW(dc,t.c_str(),-1,&label,DT_RIGHT|DT_SINGLELINE|DT_VCENTER);}
 for(int i=0;i<=5;++i){int xx=left+MulDiv(i,right-left,5);MoveToEx(dc,xx,top,nullptr);LineTo(dc,xx,bottom);auto t=i==5?std::wstring(L"Ahora"):L"-"+std::to_wstring(data.range*60*(5-i)/5)+L" s";RECT label{xx-px(30),bottom+px(2),xx+px(30),rc.bottom};DrawTextW(dc,t.c_str(),-1,&label,DT_CENTER|DT_SINGLELINE);}
 SelectObject(dc,old);DeleteObject(pen);
 constexpr const wchar_t* names[]={L"CPU",L"GPU",L"Sistema"};
 for(unsigned c=0;c<3;++c){const auto& s=data.channels[c];auto v=s.count?s.at(s.count-1).value:0;auto label=std::wstring(names[c])+L": "+(v?std::to_wstring(v)+L" °C":L"—");SetTextColor(dc,colors[c]);RECT lr{left+MulDiv(c,right-left,3),rc.top+px(3),left+MulDiv(c+1,right-left,3),top-px(4)};DrawTextW(dc,label.c_str(),-1,&lr,DT_CENTER|DT_SINGLELINE|DT_VCENTER);
  auto line=CreatePen(PS_SOLID,px(2),colors[c]);auto prev=SelectObject(dc,line);std::array<POINT,temperature_history::capacity> points;int n=0;auto flush=[&]{if(n>1)Polyline(dc,points.data(),n);else if(n==1)SetPixelV(dc,points[0].x,points[0].y,colors[c]);n=0;};for(size_t i=0;i<s.count;++i){auto p=s.at(i);if(p.tick<start||!p.value){if(n)flush();continue;}points[n++]={x(p.tick),y(p.value)};}if(n)flush();SelectObject(dc,prev);DeleteObject(line);
 }
 RestoreDC(dc,saved);
}
inline void fill_ranges(HWND h){for(auto n:temperature_history::ranges){auto label=std::to_wstring(n)+L" min";SendMessageW(h,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(label.c_str()));}}
inline void select_range(HWND h,unsigned v){auto& r=temperature_history::ranges;auto i=std::find(r.begin(),r.end(),v);SendMessageW(h,CB_SETCURSEL,i==r.end()?1:i-r.begin(),0);}
inline void read_range(HWND h,temperature_history::History& data){auto i=SendMessageW(h,CB_GETCURSEL,0,0);if(i>=0&&i<4)data.range=temperature_history::ranges[static_cast<size_t>(i)];}
}
