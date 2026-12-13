#pragma once
#include "profile_geometry.hpp"
// Native controls retain their keyboard/mouse handling. Only presentation is
// replaced; no timers, external renderer, or undocumented theme APIs.
#include <windows.h>
#include <commctrl.h>
#include <windowsx.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <initializer_list>
#include <string>
#include "../common/rounded_checkbox.hpp"
namespace dark_ui {
inline constexpr COLORREF bg=RGB(255,255,255), field=RGB(255,255,255), tab=RGB(243,243,243), line=RGB(218,218,218), fg=RGB(35,35,35), muted=RGB(105,105,105), disabled=RGB(170,170,170), blue=RGB(0,120,215), outline=RGB(0,120,215), white=RGB(255,255,255);
inline constexpr int text_px=13,help_px=11,value_px=22,battery_px=20;
inline HFONT make_font(int dpi,int size,int weight=FW_NORMAL){return CreateFontW(-MulDiv(size,dpi,96),0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");}
inline int scale(HWND h,int n){return MulDiv(n,static_cast<int>(GetDpiForWindow(h)),96);}
inline HBRUSH brush(){static HBRUSH b=CreateSolidBrush(bg);return b;}
inline HBRUSH field_brush(){static HBRUSH b=CreateSolidBrush(field);return b;}
inline void fill(HDC dc,RECT r,COLORREF c){SetDCBrushColor(dc,c);FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));}
inline void rounded(HDC dc,RECT r,int radius,COLORREF color,COLORREF border){int s=SaveDC(dc);SelectObject(dc,GetStockObject(DC_BRUSH));SelectObject(dc,GetStockObject(DC_PEN));SetDCBrushColor(dc,color);SetDCPenColor(dc,border);RoundRect(dc,r.left,r.top,r.right,r.bottom,radius,radius);RestoreDC(dc,s);}
// Shared rendering for all native owner-drawn switches.
inline void toggle(const DRAWITEMSTRUCT& d,bool on,bool known=true){
 auto rc=d.rcItem;auto dc=d.hDC;fill(dc,rc,bg);if(!known)return;
 const bool enabled=(d.itemState&ODS_DISABLED)==0&&IsWindowEnabled(d.hwndItem);
 if(!smooth_controls::toggle(dc,rc,d.hwndItem,on,enabled,bg,blue)){
  const int w=scale(d.hwndItem,36),h=scale(d.hwndItem,20),k=scale(d.hwndItem,7);
  const int x=static_cast<int>((rc.left+rc.right-w)/2),y=static_cast<int>((rc.top+rc.bottom-h)/2);
  const auto c=enabled?(on?blue:RGB(170,170,170)):RGB(210,210,210);
  rounded(dc,{x,y,x+w,y+h},h,c,c);
  const int cx=x+(on?w-scale(d.hwndItem,10):scale(d.hwndItem,10)),cy=y+h/2;
  rounded(dc,{cx-k,cy-k,cx+k,cy+k},2*k,white,white);
 }
 if(d.itemState&ODS_FOCUS){InflateRect(&rc,-scale(d.hwndItem,1),-scale(d.hwndItem,1));int saved=SaveDC(dc);SelectObject(dc,GetStockObject(NULL_BRUSH));SelectObject(dc,GetStockObject(DC_PEN));SetDCPenColor(dc,outline);RoundRect(dc,rc.left,rc.top,rc.right,rc.bottom,scale(d.hwndItem,8),scale(d.hwndItem,8));RestoreDC(dc,saved);}
}
inline void label(HDC dc,HWND h,const wchar_t* str,RECT r,UINT flags,COLORREF c=fg){int s=SaveDC(dc);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,c);if(auto f=SendMessageW(h,WM_GETFONT,0,0))SelectObject(dc,reinterpret_cast<HFONT>(f));DrawTextW(dc,str,-1,&r,flags|DT_NOPREFIX);RestoreDC(dc,s);}
inline void dot(HDC dc,RECT r,COLORREF color,COLORREF border){int s=SaveDC(dc);SelectObject(dc,GetStockObject(DC_BRUSH));SelectObject(dc,GetStockObject(DC_PEN));SetDCBrushColor(dc,color);SetDCPenColor(dc,border);Ellipse(dc,r.left,r.top,r.right,r.bottom);RestoreDC(dc,s);}
inline LRESULT colors(UINT msg,WPARAM w,LPARAM l){auto dc=reinterpret_cast<HDC>(w);auto h=reinterpret_cast<HWND>(l);bool edit=msg==WM_CTLCOLOREDIT||msg==WM_CTLCOLORLISTBOX; wchar_t cls[32]{};GetClassNameW(h,cls,32);if(lstrcmpiW(cls,L"Edit")==0)edit=true;SetTextColor(dc,IsWindowEnabled(h)?fg:disabled);SetBkColor(dc,edit?field:bg);SetBkMode(dc,OPAQUE);return reinterpret_cast<LRESULT>(edit?field_brush():brush());}
// Small monochrome vector icons; all geometry is drawn with native GDI.
// A single consistent 24-unit outline grid; native GDI, no font glyphs or assets.
// Render a small coverage mask at 4x the target pixel size, then average its
// pixels into the actual button background. No persistent bitmap or GDI+ DLL.
class IconCanvas {
 HDC target{},dc{}; int saved=0,cx=0,cy=0,size=0,side=0;
 HBITMAP bitmap{}; HGDIOBJ old_bitmap{}; HPEN pen{}; std::uint32_t* bits{};
 COLORREF ink{},paper{};
 static constexpr int samples=4,max_size=256;
 bool buffered=false;
public:
 IconCanvas(HDC h,int x,int y,int n,COLORREF color,COLORREF background,int grid=24,int stroke=2):target(h),cx(x),cy(y),size(n),ink(color),paper(background){
  if(n>0&&n<=max_size){
   side=n*samples;BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=side;bi.bmiHeader.biHeight=-side;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
   dc=CreateCompatibleDC(h);void* pixels=nullptr;
   if(dc)bitmap=CreateDIBSection(h,&bi,DIB_RGB_COLORS,&pixels,nullptr,0);
   if(bitmap&&pixels){old_bitmap=SelectObject(dc,bitmap);if(old_bitmap&&old_bitmap!=HGDI_ERROR){bits=static_cast<std::uint32_t*>(pixels);std::fill_n(bits,static_cast<size_t>(side)*side,0u);buffered=true;}}
  }
  if(!buffered){if(bitmap)DeleteObject(bitmap);if(dc)DeleteDC(dc);bitmap=nullptr;dc=target;}
  saved=SaveDC(dc);if(!saved)return;
  SetMapMode(dc,MM_ANISOTROPIC);SetWindowExtEx(dc,grid,grid,nullptr);SetViewportExtEx(dc,buffered?side:size,buffered?side:size,nullptr);SetViewportOrgEx(dc,buffered?0:cx-size/2,buffered?0:cy-size/2,nullptr);
  LOGBRUSH lb{BS_SOLID,buffered?RGB(255,255,255):ink,0};
  pen=ExtCreatePen(PS_GEOMETRIC|PS_SOLID|PS_ENDCAP_ROUND|PS_JOIN_ROUND,stroke,&lb,0,nullptr);
  if(pen)SelectObject(dc,pen);else SelectObject(dc,buffered?GetStockObject(WHITE_PEN):GetStockObject(BLACK_PEN));
  SelectObject(dc,GetStockObject(NULL_BRUSH));
 }
 ~IconCanvas(){
  if(saved)RestoreDC(dc,saved);if(pen)DeleteObject(pen);
  if(!buffered)return;
  GdiFlush();
  // In-place reduction is safe: each completed destination pixel precedes
  // the next source block. BI_RGB uses little-endian B,G,R,unused bytes.
  const auto blend=[](unsigned a,unsigned b,unsigned weight){return (a*weight+b*(samples*samples-weight)+samples*samples/2)/(samples*samples);};
  for(int y=0;y<size;++y)for(int x=0;x<size;++x){unsigned coverage=0;for(int j=0;j<samples;++j)for(int i=0;i<samples;++i)coverage+=((bits[(y*samples+j)*side+x*samples+i]&0xFFFFFFu)!=0)?1u:0u;
   bits[y*size+x]=(blend(GetRValue(ink),GetRValue(paper),coverage)<<16)|(blend(GetGValue(ink),GetGValue(paper),coverage)<<8)|blend(GetBValue(ink),GetBValue(paper),coverage);
  }
  BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=size;bi.bmiHeader.biHeight=-size;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
  // Deselect before using its bits as a DIB source; retain it until transfer finishes.
  SelectObject(dc,old_bitmap);StretchDIBits(target,cx-size/2,cy-size/2,size,size,0,0,size,size,bits,&bi,DIB_RGB_COLORS,SRCCOPY);
  DeleteObject(bitmap);DeleteDC(dc);
 }
 IconCanvas(const IconCanvas&)=delete;IconCanvas& operator=(const IconCanvas&)=delete;
 void line(int x,int y,int a,int b){if(saved){MoveToEx(dc,x,y,nullptr);LineTo(dc,a,b);}}
 void path(std::initializer_list<POINT> p){if(saved)Polyline(dc,p.begin(),static_cast<int>(p.size()));}
 void curve(int x,int y,std::initializer_list<POINT> p){if(saved){MoveToEx(dc,x,y,nullptr);PolyBezierTo(dc,p.begin(),static_cast<DWORD>(p.size()));}}
 void circle(int x,int y,int r){if(saved)Ellipse(dc,x-r,y-r,x+r,y+r);}
 void solid(std::initializer_list<POINT> p){if(saved){int s=SaveDC(dc);SelectObject(dc,GetStockObject(NULL_PEN));SelectObject(dc,GetStockObject(DC_BRUSH));SetDCBrushColor(dc,buffered?RGB(255,255,255):ink);Polygon(dc,p.begin(),static_cast<int>(p.size()));RestoreDC(dc,s);}}
 void filled_circle(int x,int y,int r){if(saved){int s=SaveDC(dc);SelectObject(dc,GetStockObject(NULL_PEN));SelectObject(dc,GetStockObject(DC_BRUSH));SetDCBrushColor(dc,buffered?RGB(255,255,255):ink);Ellipse(dc,x-r,y-r,x+r,y+r);RestoreDC(dc,s);}}
 void slash(){if(saved){int s=SaveDC(dc);LOGBRUSH b{BS_SOLID,buffered?RGB(0,0,0):paper,0};auto p=ExtCreatePen(PS_GEOMETRIC|PS_SOLID|PS_ENDCAP_ROUND|PS_JOIN_ROUND,8,&b,0,nullptr);if(p){SelectObject(dc,p);line(4,4,44,44);}RestoreDC(dc,s);if(p)DeleteObject(p);line(4,4,44,44);}}
 void rounded(int l,int t,int r,int b,int rad){if(saved)RoundRect(dc,l,t,r,b,rad,rad);}
};
inline void module_icon(HDC dc,int cx,int cy,int size,int index,COLORREF ink=fg,COLORREF paper=bg){
 IconCanvas c(dc,cx,cy,size,ink,paper,40,2);
 if(index==0){c.circle(20,20,8);c.line(20,3,20,8);c.line(20,32,20,37);c.line(3,20,8,20);c.line(32,20,37,20);c.line(8,8,12,12);c.line(28,28,32,32);c.line(8,32,12,28);c.line(28,12,32,8);}
 else if(index==1){c.curve(17,16,{{9,14},{9,4},{16,3},{23,2},{30,9},{24,15}});c.line(24,15,22,17);c.curve(25,19,{{31,14},{39,19},{36,26},{34,33},{24,35},{22,27}});c.line(22,27,22,23);c.curve(17,25,{{19,33},{10,38},{5,31},{1,25},{4,16},{12,18}});c.line(12,18,16,20);c.circle(20,20,4);}
 else if(index==2){for(int i=0;i<3;++i){int y=9+11*i,x=i==0?14:i==1?27:18;c.line(4,y,x-4,y);c.line(x+4,y,36,y);c.circle(x,y,4);}}
 else if(index==3){c.curve(5,29,{{-1,16},{7,5},{20,5},{33,5},{41,16},{35,29},{35,32},{32,32},{32,32}});c.line(32,32,8,32);c.curve(8,32,{{5,32},{5,31},{5,29}});c.line(20,8,20,11);c.line(9,14,12,17);c.line(31,14,28,17);c.line(20,26,28,15);c.filled_circle(20,26,3);}
 else if(index==4){c.rounded(9,9,31,31,8);for(int p:{14,20,26}){c.line(p,4,p,9);c.line(p,31,p,36);c.line(4,p,9,p);c.line(31,p,36,p);}c.solid({{22,13},{15,21},{21,21},{18,27},{26,18},{20,18}});}

}
inline void emblem(HDC dc,int cx,int cy,int size,COLORREF ink,COLORREF paper){
 IconCanvas c(dc,cx,cy,size,ink,paper,64,1);
 c.solid({{3,2},{15,19},{30,32},{32,62},{21,47},{21,36},{14,29},{14,46},{3,35}});
 c.solid({{61,2},{49,19},{34,32},{32,62},{43,47},{43,36},{50,29},{50,46},{61,35}});
}
inline void cooling_icon(HDC dc,int cx,int cy,int size,int index,COLORREF ink,COLORREF paper){
 if(index==1){module_icon(dc,cx-size/6,cy,size*2/3,1,ink,paper);IconCanvas c(dc,cx+size/3,cy,size/2,ink,paper);c.path({{4,10},{12,2},{20,10}});c.line(12,2,12,22);return;}
 IconCanvas c(dc,cx,cy,size,ink,paper,24,2);
 if(index==0){c.curve(3,10,{{3,2},{13,1},{19,5}});c.path({{22,2},{22,8},{16,8}});c.line(19,5,22,8);c.curve(21,14,{{21,22},{11,23},{5,19}});c.path({{2,22},{2,16},{8,16}});c.line(5,19,2,16);}
 else if(index==2){for(int i=0;i<3;++i){int y=5+7*i,x=i==0?8:i==1?16:10;c.line(2,y,x-3,y);c.line(x+3,y,22,y);c.circle(x,y,3);}}
 else{c.rounded(5,2,11,17,6);c.circle(8,18,5);c.line(8,7,8,18);c.filled_circle(8,18,2);c.path({{15,20},{18,14},{21,15},{23,7}});}
}
// RGB destination icons share the same vector renderer as navigation.
inline void rgb_device_icon(HDC dc,int cx,int cy,int size,int index,COLORREF ink=fg,COLORREF paper=bg){
 if(index==2){{IconCanvas c(dc,cx,cy,size,ink,paper,32,2);c.rounded(5,3,27,24,3);c.path({{5,24},{1,29},{31,29},{27,24}});}emblem(dc,cx,cy-size/12,size*45/100,ink,paper);return;}
 IconCanvas c(dc,cx,cy,size,ink,paper,32,2);
 if(index==0){c.rounded(2,6,30,26,5);for(int y:{11,16})for(int x:{6,11,16,21,26})c.line(x,y,x+1,y);c.line(8,21,24,21);}
 else if(index==1){c.rounded(5,5,27,27,7);c.curve(10,20,{{4,12},{11,8},{16,8},{21,8},{28,12},{22,20}});c.line(16,17,21,11);c.filled_circle(16,17,1);}

}
inline void rgb_label_icon(HDC dc,int cx,int cy,int size,unsigned kind,COLORREF ink=fg){
 if(kind==3){module_icon(dc,cx,cy,size,0,ink);return;}
 IconCanvas c(dc,cx,cy,size,ink,bg,24,2);
 if(kind==2){c.path({{10,2},{12,9},{19,11},{12,13},{10,20},{8,13},{1,11},{8,9},{10,2}});c.line(19,2,19,6);c.line(17,4,21,4);c.line(20,17,20,23);c.line(17,20,23,20);}
 else if(kind==4){c.path({{3,18},{12,6},{21,18}});c.line(12,6,12,22);}
 else{c.path({{2,12},{8,6},{8,18},{2,12}});c.path({{22,12},{16,6},{16,18},{22,12}});}
}
inline void power_icon(HDC dc,int cx,int cy,int size,int index,COLORREF paper){IconCanvas c(dc,cx,cy,size,fg,paper,40,2);if(index<2){c.rounded(8,8,32,32,6);for(int p:{13,20,27}){c.line(p,3,p,8);c.line(p,32,p,37);c.line(3,p,8,p);c.line(32,p,37,p);}if(index==0)c.path({{12,22},{16,22},{19,15},{23,25},{26,18},{29,18}});else c.solid({{22,12},{14,22},{20,22},{17,29},{27,18},{21,18}});}else{c.rounded(3,9,37,32,6);for(int x:{13,27}){c.circle(x,20,7);c.filled_circle(x,20,2);c.line(x,16,x+2,14);c.line(x+4,20,x+6,22);c.line(x,24,x-2,26);c.line(x-4,20,x-6,18);}c.path({{8,32},{8,36},{22,36},{22,32}});c.line(3,5,3,36);}}
inline void text_font(HDC dc,HFONT font,const wchar_t* value,RECT r,UINT flags,COLORREF color=fg){int s=SaveDC(dc);SelectObject(dc,font);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,color);DrawTextW(dc,value,-1,&r,flags|DT_NOPREFIX);RestoreDC(dc,s);}
enum class ActionIcon : unsigned { Save=1, Reset, Check, Battery, Stop, Cancel, Export, Import, Repeat, Gear, Info };
inline void action_glyph(IconCanvas& c,ActionIcon icon){switch(icon){
 case ActionIcon::Save:c.path({{4,3},{17,3},{21,7},{21,21},{3,21},{3,3},{4,3}});c.path({{7,3},{7,10},{16,10},{16,3}});c.rounded(7,14,17,21,1);break;
 case ActionIcon::Reset:c.curve(4,10,{{6,3},{17,2},{20,9},{25,18},{12,25},{5,18}});c.path({{3,4},{3,11},{10,11}});break;
 case ActionIcon::Check:c.path({{4,12},{10,18},{21,6}});break;
 case ActionIcon::Battery:c.rounded(2,6,20,18,2);c.path({{20,10},{23,10},{23,14},{20,14}});c.path({{11,8},{8,13},{13,13},{10,16}});break;
 case ActionIcon::Stop:c.rounded(5,5,19,19,2);break;
 case ActionIcon::Cancel:c.line(5,5,19,19);c.line(5,19,19,5);break;
 case ActionIcon::Export:case ActionIcon::Import:c.path({{4,3},{15,3},{20,8},{20,21},{4,21},{4,3}});c.path({{15,3},{15,8},{20,8}});if(icon==ActionIcon::Export){c.line(12,18,12,10);c.path({{8,14},{12,10},{16,14}});}else{c.line(12,10,12,18);c.path({{8,14},{12,18},{16,14}});}break;
 case ActionIcon::Repeat:c.path({{3,8},{3,5},{19,5},{19,9}});c.path({{15,5},{19,9},{23,5}});c.path({{21,16},{21,19},{5,19},{5,15}});c.path({{1,19},{5,15},{9,19}});break;
 case ActionIcon::Gear:c.circle(12,12,4);c.path({{10,2},{14,2},{15,5},{18,6},{21,5},{23,9},{20,11},{20,13},{23,15},{21,19},{18,18},{15,19},{14,22},{10,22},{9,19},{6,18},{3,19},{1,15},{4,13},{4,11},{1,9},{3,5},{6,6},{9,5},{10,2}});break;
 case ActionIcon::Info:c.circle(12,12,10);c.line(12,11,12,17);c.circle(12,7,1);break;
 }}
inline void paint_action(HWND h,HDC dc,ActionIcon icon){RECT r{};GetClientRect(h,&r);const auto state=SendMessageW(h,BM_GETSTATE,0,0);const auto paper=(state&BST_PUSHED)?RGB(225,225,225):tab;const auto ink=IsWindowEnabled(h)?fg:disabled;fill(dc,r,bg);rounded(dc,r,scale(h,7),paper,GetFocus()==h?outline:line);wchar_t t[256]{};GetWindowTextW(h,t,256);std::wstring title=t;bool header=false,expanded=false;if(!title.empty()&&(title.back()==L'▾'||title.back()==L'▴')){header=true;expanded=title.back()==L'▴';title.pop_back();if(!title.empty()&&title.back()==L' ')title.pop_back();}
 int save=SaveDC(dc);if(auto f=SendMessageW(h,WM_GETFONT,0,0))SelectObject(dc,reinterpret_cast<HFONT>(f));SIZE extent{};GetTextExtentPoint32W(dc,title.c_str(),static_cast<int>(title.size()),&extent);RestoreDC(dc,save);int n=scale(h,16),gap=scale(h,6),width=r.right-r.left,cy=(r.top+r.bottom)/2;int start=header?scale(h,10):(std::max)(scale(h,4),(width-static_cast<int>(extent.cx)-n-gap)/2);{IconCanvas c(dc,start+n/2,cy,n,ink,paper);action_glyph(c,icon);}RECT text=r;text.left=start+n+gap;text.right-=header?scale(h,27):scale(h,4);label(dc,h,title.c_str(),text,(header?DT_CENTER:DT_LEFT)|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS,ink);if(header){IconCanvas c(dc,width-scale(h,15),cy,scale(h,15),ink,paper);if(expanded)c.path({{5,15},{12,8},{19,15}});else c.path({{5,9},{12,16},{19,9}});}}
inline LRESULT CALLBACK action_proc(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR data){if(m==WM_NCDESTROY){RemoveWindowSubclass(h,action_proc,id);return DefSubclassProc(h,m,w,l);}if(m==WM_PAINT){PAINTSTRUCT ps{};auto dc=BeginPaint(h,&ps);paint_action(h,dc,static_cast<ActionIcon>(data));EndPaint(h,&ps);return 0;}if(m==WM_PRINTCLIENT){paint_action(h,reinterpret_cast<HDC>(w),static_cast<ActionIcon>(data));return 0;}if(m==WM_ERASEBKGND)return TRUE;auto result=DefSubclassProc(h,m,w,l);switch(m){case WM_SETTEXT:case WM_SETFONT:case WM_ENABLE:case WM_SETFOCUS:case WM_KILLFOCUS:case WM_SIZE:case WM_LBUTTONDOWN:case WM_LBUTTONUP:case WM_KEYDOWN:case WM_KEYUP:case BM_SETSTATE:InvalidateRect(h,nullptr,FALSE);break;}return result;}
inline void action_button(HWND h,ActionIcon icon){SetWindowSubclass(h,action_proc,77,static_cast<DWORD_PTR>(icon));InvalidateRect(h,nullptr,FALSE);}
inline void profile_icon(HDC dc,int cx,int cy,int size,int index,COLORREF ink=fg,COLORREF paper=bg){
 IconCanvas c(dc,cx,cy,size,ink,paper,predator_icons::grid,predator_icons::stroke);predator_icons::profile(c,index);
}
inline void osd_icon(HDC dc,int cx,int cy,int size,int state,COLORREF ink,COLORREF paper){IconCanvas c(dc,cx,cy,size,ink,paper,predator_icons::grid,predator_icons::stroke);predator_icons::osd(c,state);}
enum Kind:UINT_PTR {Combo=1, Slider, Tabs, Divider, Edit, Text};
inline void draw_combo_item(const DRAWITEMSTRUCT& d){auto dc=d.hDC;auto r=d.rcItem;const bool sel=(d.itemState&ODS_SELECTED)!=0;fill(dc,r,sel?RGB(225,239,252):field);wchar_t s[256]{};if(d.itemID!=static_cast<UINT>(-1)&&SendMessageW(d.hwndItem,CB_GETLBTEXTLEN,d.itemID,0)<256)SendMessageW(d.hwndItem,CB_GETLBTEXT,d.itemID,reinterpret_cast<LPARAM>(s));r.left+=scale(d.hwndItem,9);label(dc,d.hwndItem,s,r,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS,(d.itemState&ODS_DISABLED)?disabled:fg);}
inline LRESULT CALLBACK paint(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR kind,DWORD_PTR data){
 if(m==WM_NCDESTROY){RemoveWindowSubclass(h,paint,kind);return DefSubclassProc(h,m,w,l);}
 if(kind==Edit){ // native text editing, with a thin rounded nonclient border
  if(m==WM_NCCALCSIZE){auto r=w?&reinterpret_cast<NCCALCSIZE_PARAMS*>(l)->rgrc[0]:reinterpret_cast<RECT*>(l);InflateRect(r,-scale(h,5),-scale(h,3));return 0;}
  if(m==WM_NCPAINT){auto dc=GetWindowDC(h);if(dc){RECT r{};GetWindowRect(h,&r);OffsetRect(&r,-r.left,-r.top);RECT c{};GetClientRect(h,&c);POINT p{};ClientToScreen(h,&p);RECT wr{};GetWindowRect(h,&wr);OffsetRect(&c,p.x-wr.left,p.y-wr.top);ExcludeClipRect(dc,c.left,c.top,c.right,c.bottom);fill(dc,r,bg);rounded(dc,r,scale(h,18),field,GetFocus()==h?outline:line);ReleaseDC(h,dc);}return 0;}
  auto v=DefSubclassProc(h,m,w,l);if(m==WM_SETFOCUS||m==WM_KILLFOCUS||m==WM_ENABLE)RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE|RDW_FRAME);return v;
 }
 if(m==WM_ERASEBKGND)return 1;
 if(m==WM_PAINT){PAINTSTRUCT ps{};auto dc=BeginPaint(h,&ps);RECT r{};GetClientRect(h,&r);fill(dc,r,bg);const bool enabled=IsWindowEnabled(h)!=FALSE;const auto ink=enabled?(kind==Text&&data==1?muted:fg):disabled;const int p=scale(h,1);wchar_t s[256]{};GetWindowTextW(h,s,256);
  if(kind==Combo){rounded(dc,r,scale(h,22),field,GetFocus()==h?outline:line);int idx=static_cast<int>(SendMessageW(h,CB_GETCURSEL,0,0));if(idx>=0&&SendMessageW(h,CB_GETLBTEXTLEN,idx,0)<256)SendMessageW(h,CB_GETLBTEXT,idx,reinterpret_cast<LPARAM>(s));RECT tr=r;tr.left+=scale(h,10);tr.right-=scale(h,24);label(dc,h,s,tr,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS,ink);int x=r.right-scale(h,14),y=(r.top+r.bottom)/2;auto old=SelectObject(dc,GetStockObject(DC_PEN));SetDCPenColor(dc,ink);MoveToEx(dc,x-scale(h,4),y-scale(h,2),nullptr);LineTo(dc,x,y+scale(h,2));LineTo(dc,x+scale(h,5),y-scale(h,3));SelectObject(dc,old);}
  else if(kind==Slider){RECT thumb{},channel{};SendMessageW(h,TBM_GETTHUMBRECT,0,reinterpret_cast<LPARAM>(&thumb));SendMessageW(h,TBM_GETCHANNELRECT,0,reinterpret_cast<LPARAM>(&channel));int x=(thumb.left+thumb.right)/2,y=(thumb.top+thumb.bottom)/2;int left=channel.left,right=channel.right;RECT bar{left,y-scale(h,2),right,y+scale(h,2)};rounded(dc,bar,scale(h,4),line,line);bar.right=(std::max)(left,(std::min)(right,x));if(bar.right>bar.left)rounded(dc,bar,scale(h,4),enabled?RGB(225,225,225):RGB(245,245,245),enabled?RGB(225,225,225):RGB(245,245,245));int rad=scale(h,8);dot(dc,{x-rad,y-rad,x+rad,y+rad},white,GetFocus()==h?outline:line);}
  else if(kind==Tabs){int cur=TabCtrl_GetCurSel(h);for(int i=0;i<TabCtrl_GetItemCount(h);++i){RECT t{};if(!TabCtrl_GetItemRect(h,i,&t))continue;InflateRect(&t,-p,-p);TCITEMW item{};item.mask=TCIF_TEXT;item.pszText=s;item.cchTextMax=256;TabCtrl_GetItem(h,i,&item);const auto paper=i==cur&&(data==2||data==3)?RGB(231,242,251):tab;rounded(dc,t,scale(h,9),paper,i==cur?outline:line);if(data==2||data==3){int saved=SaveDC(dc);if(auto f=SendMessageW(h,WM_GETFONT,0,0))SelectObject(dc,reinterpret_cast<HFONT>(f));SIZE e{};GetTextExtentPoint32W(dc,s,lstrlenW(s),&e);RestoreDC(dc,saved);int icon=scale(h,data==3?20:26),gap=scale(h,5);int left=t.left+(std::max)(scale(h,3),(static_cast<int>(t.right-t.left-e.cx)-icon-gap)/2);if(data==3)cooling_icon(dc,left+icon/2,(t.top+t.bottom)/2,icon,i,enabled?(i==cur?blue:fg):disabled,paper);else rgb_device_icon(dc,left+icon/2,(t.top+t.bottom)/2,icon,i,enabled?(i==cur?blue:fg):disabled,paper);t.left=left+icon+gap;label(dc,h,s,t,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS,ink);}else label(dc,h,s,t,DT_CENTER|DT_VCENTER|DT_SINGLELINE,ink);}}
  else if(kind==Divider){fill(dc,r,line);}
  else if(kind==Text){const auto style=GetWindowLongPtrW(h,GWL_STYLE);const auto type=style&SS_TYPEMASK;const UINT align=type==SS_RIGHT?DT_RIGHT:type==SS_CENTER?DT_CENTER:DT_LEFT;if(data>=2){int n=scale(h,16);rgb_label_icon(dc,r.left+n/2,(r.top+r.bottom)/2,n,static_cast<unsigned>(data),ink);r.left+=n+scale(h,5);}label(dc,h,s,r,align|((style&SS_NOPREFIX)?DT_WORDBREAK|DT_NOPREFIX:DT_SINGLELINE)|((style&SS_ENDELLIPSIS)?DT_END_ELLIPSIS:0),ink);}
  EndPaint(h,&ps);return 0;
 }
 auto result=DefSubclassProc(h,m,w,l);
 switch(m){case WM_SETTEXT:case WM_SETFONT:case WM_ENABLE:case WM_SETFOCUS:case WM_KILLFOCUS:case WM_SIZE:case WM_LBUTTONDOWN:case WM_LBUTTONUP:case WM_KEYDOWN:case WM_KEYUP:case BM_SETCHECK:case CB_SETCURSEL:case TBM_SETPOS:case TCM_SETCURSEL:InvalidateRect(h,nullptr,FALSE);break;case WM_MOUSEMOVE:if(w&MK_LBUTTON)InvalidateRect(h,nullptr,FALSE);break;}
 return result;
}
inline DWORD style_for(const wchar_t* cls,DWORD style){if(lstrcmpiW(cls,L"ComboBox")==0)return style|CBS_OWNERDRAWFIXED|CBS_HASSTRINGS;return style;}
inline void attach(HWND h,const wchar_t* cls,DWORD style){if(lstrcmpiW(cls,L"Button")==0&&(style&BS_TYPEMASK)==BS_AUTOCHECKBOX){rounded_checkbox::attach(h);return;}UINT_PTR k=0;if(lstrcmpiW(cls,L"ComboBox")==0){k=Combo;SendMessageW(h,CB_SETITEMHEIGHT,static_cast<WPARAM>(-1),scale(h,25));SendMessageW(h,CB_SETITEMHEIGHT,0,scale(h,26));}else if(lstrcmpiW(cls,TRACKBAR_CLASSW)==0)k=Slider;else if(lstrcmpiW(cls,WC_TABCONTROLW)==0)k=Tabs;else if(lstrcmpiW(cls,L"Static")==0){const auto type=style&SS_TYPEMASK;if(type==SS_ETCHEDHORZ||type==SS_ETCHEDVERT)k=Divider;else if(type==SS_LEFT||type==SS_CENTER||type==SS_RIGHT)k=Text;}else if(lstrcmpiW(cls,L"Edit")==0&&!(style&ES_MULTILINE))k=Edit;if(k){SetWindowSubclass(h,paint,k,0);if(k==Edit){SetWindowLongPtrW(h,GWL_EXSTYLE,GetWindowLongPtrW(h,GWL_EXSTYLE)&~WS_EX_CLIENTEDGE);SetWindowPos(h,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);}}}
inline void help_label(HWND h,HFONT font){SendMessageW(h,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);SetWindowSubclass(h,paint,Text,1);InvalidateRect(h,nullptr,FALSE);}
}
