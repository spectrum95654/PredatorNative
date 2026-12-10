#pragma once
// Native controls retain their keyboard/mouse handling. Only presentation is
// replaced; no timers, external renderer, or undocumented theme APIs.
#include <windows.h>
#include <commctrl.h>
#include <windowsx.h>
#include <algorithm>
#include <initializer_list>
#include <string>
#include "../common/rounded_checkbox.hpp"
namespace dark_ui {
inline constexpr COLORREF bg=RGB(255,255,255), field=RGB(255,255,255), tab=RGB(243,243,243), line=RGB(218,218,218), fg=RGB(35,35,35), muted=RGB(105,105,105), disabled=RGB(170,170,170), blue=RGB(0,120,215), outline=RGB(0,120,215), white=RGB(255,255,255);
inline int scale(HWND h,int n){return MulDiv(n,static_cast<int>(GetDpiForWindow(h)),96);}
inline HBRUSH brush(){static HBRUSH b=CreateSolidBrush(bg);return b;}
inline HBRUSH field_brush(){static HBRUSH b=CreateSolidBrush(field);return b;}
inline void fill(HDC dc,RECT r,COLORREF c){SetDCBrushColor(dc,c);FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));}
inline void rounded(HDC dc,RECT r,int radius,COLORREF color,COLORREF border){int s=SaveDC(dc);SelectObject(dc,GetStockObject(DC_BRUSH));SelectObject(dc,GetStockObject(DC_PEN));SetDCBrushColor(dc,color);SetDCPenColor(dc,border);RoundRect(dc,r.left,r.top,r.right,r.bottom,radius,radius);RestoreDC(dc,s);}
inline void label(HDC dc,HWND h,const wchar_t* str,RECT r,UINT flags,COLORREF c=fg){int s=SaveDC(dc);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,c);if(auto f=SendMessageW(h,WM_GETFONT,0,0))SelectObject(dc,reinterpret_cast<HFONT>(f));DrawTextW(dc,str,-1,&r,flags|DT_NOPREFIX);RestoreDC(dc,s);}
inline void dot(HDC dc,RECT r,COLORREF color,COLORREF border){int s=SaveDC(dc);SelectObject(dc,GetStockObject(DC_BRUSH));SelectObject(dc,GetStockObject(DC_PEN));SetDCBrushColor(dc,color);SetDCPenColor(dc,border);Ellipse(dc,r.left,r.top,r.right,r.bottom);RestoreDC(dc,s);}
inline LRESULT colors(UINT msg,WPARAM w,LPARAM l){auto dc=reinterpret_cast<HDC>(w);auto h=reinterpret_cast<HWND>(l);bool edit=msg==WM_CTLCOLOREDIT||msg==WM_CTLCOLORLISTBOX; wchar_t cls[32]{};GetClassNameW(h,cls,32);if(lstrcmpiW(cls,L"Edit")==0)edit=true;SetTextColor(dc,IsWindowEnabled(h)?fg:disabled);SetBkColor(dc,edit?field:bg);SetBkMode(dc,edit?OPAQUE:TRANSPARENT);return reinterpret_cast<LRESULT>(edit?field_brush():brush());}
// Small monochrome vector icons; all geometry is drawn with native GDI.
// A single consistent 24-unit outline grid; native GDI, no font glyphs or assets.
class IconCanvas {
 HDC dc; int saved; HPEN pen;
public:
 IconCanvas(HDC h,int cx,int cy,int size,COLORREF ink):dc(h),saved(SaveDC(h)),pen(CreatePen(PS_SOLID,2,ink)){
  SetMapMode(dc,MM_ANISOTROPIC);SetWindowExtEx(dc,24,24,nullptr);SetViewportExtEx(dc,size,size,nullptr);SetViewportOrgEx(dc,cx-size/2,cy-size/2,nullptr);
  SelectObject(dc,pen);SelectObject(dc,GetStockObject(NULL_BRUSH));
 }
 ~IconCanvas(){RestoreDC(dc,saved);DeleteObject(pen);}
 void line(int x,int y,int a,int b){MoveToEx(dc,x,y,nullptr);LineTo(dc,a,b);}
 void path(std::initializer_list<POINT> p){Polyline(dc,p.begin(),static_cast<int>(p.size()));}
 void curve(int x,int y,std::initializer_list<POINT> p){MoveToEx(dc,x,y,nullptr);PolyBezierTo(dc,p.begin(),static_cast<DWORD>(p.size()));}
 void circle(int x,int y,int r){Ellipse(dc,x-r,y-r,x+r,y+r);}
 void rounded(int l,int t,int r,int b,int rad){RoundRect(dc,l,t,r,b,rad,rad);}
};
inline void module_icon(HDC dc,int cx,int cy,int size,int index,COLORREF ink=fg){
 IconCanvas c(dc,cx,cy,size,ink);
 if(index==0){c.rounded(2,5,22,19,4);for(int y:{9,12})for(int x:{5,9,13,17})c.line(x,y,x+2,y);c.line(7,16,17,16);}
 else if(index==1){ // fan: three rounded blades around a clear hub
  c.circle(12,12,2);
  c.curve(10,10,{{5,10},{3,6},{6,3},{9,0},{13,3},{13,6},{13,8},{12,9},{12,10}});
  c.curve(14,11,{{16,6},{21,6},{22,10},{23,14},{20,17},{17,16},{15,15},{14,14},{14,13}});
  c.curve(12,14,{{15,18},{12,22},{8,21},{4,20},{3,16},{6,14},{8,13},{9,13},{10,13}});
 }else if(index==3){ // speedometer: explicit upper arc, not GDI's ambiguous Arc direction
  c.curve(4,19,{{-1,13},{4,4},{12,4},{20,4},{25,13},{20,19}});
  c.line(12,15,17,10);c.circle(12,15,1);c.line(6,12,8,12);c.line(12,7,12,9);c.line(16,19,8,19);
 }else { // symmetric six-tooth gear and open centre
  c.path({{10,2},{14,2},{15,5},{17,6},{20,5},{22,9},{20,12},{22,15},{20,19},{17,18},{15,19},{14,22},{10,22},{9,19},{7,18},{4,19},{2,15},{4,12},{2,9},{4,5},{7,6},{9,5},{10,2}});c.circle(12,12,4);
 }
}
inline void profile_icon(HDC dc,int cx,int cy,int size,int index,COLORREF ink=fg){
 IconCanvas c(dc,cx,cy,size,ink);
 if(index==0){ // leaf
  c.curve(5,19,{{1,15},{4,8},{10,6},{14,5},{18,5},{21,3},{21,12},{18,19},{12,20},{9,21},{7,21},{5,19}});c.curve(3,22,{{7,17},{11,13},{16,10}});
 }else if(index==1){ // moon
  c.curve(20,16,{{16,23},{7,23},{3,16},{0,10},{4,4},{10,3},{7,8},{9,13},{13,15},{15,17},{18,17},{20,16}});
 }else if(index==2){ // balance
  c.line(12,3,12,21);c.line(6,21,18,21);c.line(4,6,20,6);
  c.path({{6,7},{2,14},{10,14},{6,7}});c.path({{18,7},{14,14},{22,14},{18,7}});
  c.curve(2,14,{{3,18},{9,18},{10,14}});c.curve(14,14,{{15,18},{21,18},{22,14}});
 }else if(index==3){c.path({{13,2},{4,13},{11,13},{10,22},{20,10},{13,10},{13,2}});}
 else { // flame
  c.curve(12,2,{{12,7},{20,10},{20,15},{20,20},{16,22},{12,22},{6,22},{3,18},{4,14},{5,10},{8,9},{9,6},{9,10},{11,10},{12,8},{13,6},{12,4},{12,2}});
  c.curve(12,13,{{13,16},{16,17},{15,19},{14,22},{9,22},{9,19},{9,17},{11,16},{12,13}});
 }
}
enum Kind:UINT_PTR {Combo=1, Slider, Tabs, Divider, Edit};
inline void draw_combo_item(const DRAWITEMSTRUCT& d){auto dc=d.hDC;auto r=d.rcItem;const bool sel=(d.itemState&ODS_SELECTED)!=0;fill(dc,r,sel?RGB(225,239,252):field);wchar_t s[256]{};if(d.itemID!=static_cast<UINT>(-1)&&SendMessageW(d.hwndItem,CB_GETLBTEXTLEN,d.itemID,0)<256)SendMessageW(d.hwndItem,CB_GETLBTEXT,d.itemID,reinterpret_cast<LPARAM>(s));r.left+=scale(d.hwndItem,9);label(dc,d.hwndItem,s,r,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS,(d.itemState&ODS_DISABLED)?disabled:fg);}
inline LRESULT CALLBACK paint(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR kind,DWORD_PTR){
 if(m==WM_NCDESTROY){RemoveWindowSubclass(h,paint,kind);return DefSubclassProc(h,m,w,l);}
 if(kind==Edit){ // native text editing, with a thin rounded nonclient border
  if(m==WM_NCCALCSIZE){auto r=w?&reinterpret_cast<NCCALCSIZE_PARAMS*>(l)->rgrc[0]:reinterpret_cast<RECT*>(l);InflateRect(r,-scale(h,5),-scale(h,3));return 0;}
  if(m==WM_NCPAINT){auto dc=GetWindowDC(h);if(dc){RECT r{};GetWindowRect(h,&r);OffsetRect(&r,-r.left,-r.top);RECT c{};GetClientRect(h,&c);POINT p{};ClientToScreen(h,&p);RECT wr{};GetWindowRect(h,&wr);OffsetRect(&c,p.x-wr.left,p.y-wr.top);ExcludeClipRect(dc,c.left,c.top,c.right,c.bottom);fill(dc,r,bg);rounded(dc,r,scale(h,18),field,GetFocus()==h?outline:line);ReleaseDC(h,dc);}return 0;}
  auto v=DefSubclassProc(h,m,w,l);if(m==WM_SETFOCUS||m==WM_KILLFOCUS||m==WM_ENABLE)RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE|RDW_FRAME);return v;
 }
 if(m==WM_ERASEBKGND)return 1;
 if(m==WM_PAINT){PAINTSTRUCT ps{};auto dc=BeginPaint(h,&ps);RECT r{};GetClientRect(h,&r);fill(dc,r,bg);const bool enabled=IsWindowEnabled(h)!=FALSE;const auto ink=enabled?fg:disabled;const int p=scale(h,1);wchar_t s[256]{};GetWindowTextW(h,s,256);
  if(kind==Combo){rounded(dc,r,scale(h,22),field,GetFocus()==h?outline:line);int idx=static_cast<int>(SendMessageW(h,CB_GETCURSEL,0,0));if(idx>=0&&SendMessageW(h,CB_GETLBTEXTLEN,idx,0)<256)SendMessageW(h,CB_GETLBTEXT,idx,reinterpret_cast<LPARAM>(s));RECT tr=r;tr.left+=scale(h,10);tr.right-=scale(h,24);label(dc,h,s,tr,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS,ink);int x=r.right-scale(h,14),y=(r.top+r.bottom)/2;auto old=SelectObject(dc,GetStockObject(DC_PEN));SetDCPenColor(dc,ink);MoveToEx(dc,x-scale(h,4),y-scale(h,2),nullptr);LineTo(dc,x,y+scale(h,2));LineTo(dc,x+scale(h,5),y-scale(h,3));SelectObject(dc,old);}
  else if(kind==Slider){RECT thumb{},channel{};SendMessageW(h,TBM_GETTHUMBRECT,0,reinterpret_cast<LPARAM>(&thumb));SendMessageW(h,TBM_GETCHANNELRECT,0,reinterpret_cast<LPARAM>(&channel));int x=(thumb.left+thumb.right)/2,y=(thumb.top+thumb.bottom)/2;int left=channel.left,right=channel.right;RECT bar{left,y-scale(h,2),right,y+scale(h,2)};rounded(dc,bar,scale(h,4),line,line);bar.right=(std::max)(left,(std::min)(right,x));if(bar.right>bar.left)rounded(dc,bar,scale(h,4),enabled?RGB(225,225,225):RGB(245,245,245),enabled?RGB(225,225,225):RGB(245,245,245));int rad=scale(h,8);dot(dc,{x-rad,y-rad,x+rad,y+rad},white,GetFocus()==h?outline:line);}
  else if(kind==Tabs){int cur=TabCtrl_GetCurSel(h);for(int i=0;i<TabCtrl_GetItemCount(h);++i){RECT t{};if(!TabCtrl_GetItemRect(h,i,&t))continue;InflateRect(&t,-p,-p);TCITEMW item{};item.mask=TCIF_TEXT;item.pszText=s;item.cchTextMax=256;TabCtrl_GetItem(h,i,&item);rounded(dc,t,scale(h,9),tab,i==cur?outline:line);label(dc,h,s,t,DT_CENTER|DT_VCENTER|DT_SINGLELINE,ink);}}
  else if(kind==Divider){fill(dc,r,line);}
  EndPaint(h,&ps);return 0;
 }
 auto result=DefSubclassProc(h,m,w,l);
 switch(m){case WM_SETTEXT:case WM_SETFONT:case WM_ENABLE:case WM_SETFOCUS:case WM_KILLFOCUS:case WM_SIZE:case WM_LBUTTONDOWN:case WM_LBUTTONUP:case WM_KEYDOWN:case WM_KEYUP:case BM_SETCHECK:case CB_SETCURSEL:case TBM_SETPOS:case TCM_SETCURSEL:InvalidateRect(h,nullptr,FALSE);break;case WM_MOUSEMOVE:if(w&MK_LBUTTON)InvalidateRect(h,nullptr,FALSE);break;}
 return result;
}
inline DWORD style_for(const wchar_t* cls,DWORD style){if(lstrcmpiW(cls,L"ComboBox")==0)return style|CBS_OWNERDRAWFIXED|CBS_HASSTRINGS;return style;}
inline void attach(HWND h,const wchar_t* cls,DWORD style){if(lstrcmpiW(cls,L"Button")==0&&(style&BS_TYPEMASK)==BS_AUTOCHECKBOX){rounded_checkbox::attach(h);return;}UINT_PTR k=0;if(lstrcmpiW(cls,L"ComboBox")==0){k=Combo;SendMessageW(h,CB_SETITEMHEIGHT,static_cast<WPARAM>(-1),scale(h,25));SendMessageW(h,CB_SETITEMHEIGHT,0,scale(h,26));}else if(lstrcmpiW(cls,TRACKBAR_CLASSW)==0)k=Slider;else if(lstrcmpiW(cls,WC_TABCONTROLW)==0)k=Tabs;else if(lstrcmpiW(cls,L"Static")==0&&((style&SS_TYPEMASK)==SS_ETCHEDHORZ||(style&SS_TYPEMASK)==SS_ETCHEDVERT))k=Divider;else if(lstrcmpiW(cls,L"Edit")==0&&!(style&ES_MULTILINE))k=Edit;if(k){SetWindowSubclass(h,paint,k,0);if(k==Edit){SetWindowLongPtrW(h,GWL_EXSTYLE,GetWindowLongPtrW(h,GWL_EXSTYLE)&~WS_EX_CLIENTEDGE);SetWindowPos(h,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);}}}
}
