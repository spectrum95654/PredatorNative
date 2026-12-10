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
inline void module_icon(HDC dc,int cx,int cy,int size,int index,COLORREF ink=fg){
 const int saved=SaveDC(dc);SetMapMode(dc,MM_ANISOTROPIC);SetWindowExtEx(dc,24,24,nullptr);SetViewportExtEx(dc,size,size,nullptr);SetViewportOrgEx(dc,cx-size/2,cy-size/2,nullptr);
 auto pen=CreatePen(PS_SOLID,2,ink);SelectObject(dc,pen);SelectObject(dc,GetStockObject(NULL_BRUSH));
 auto line=[&](int x,int y,int a,int b){MoveToEx(dc,x,y,nullptr);LineTo(dc,a,b);};
 if(index==0){RoundRect(dc,2,5,22,19,4,4);for(int y:{9,12})for(int x:{5,9,13,17})line(x,y,x+2,y);line(7,16,17,16);}
 else if(index==1){Ellipse(dc,10,10,14,14);POINT a[]={{12,10},{7,7},{7,3},{12,2},{16,5},{14,10}};POINT b[]={{14,12},{17,7},{21,7},{22,12},{19,16},{14,14}};POINT c[]={{12,14},{17,17},{17,21},{12,22},{8,19},{10,14}};POINT d[]={{10,12},{7,17},{3,17},{2,12},{5,8},{10,10}};for(auto p:{a,b,c,d})Polyline(dc,p,6);}
 else if(index==3){Arc(dc,2,3,22,23,3,19,21,19);line(12,15,18,9);Ellipse(dc,11,14,13,16);line(5,12,7,12);line(12,6,12,8);line(19,12,21,12);}
 else {POINT a[]={{9,3},{15,3},{16,6},{19,6},{21,10},{19,12},{21,14},{19,18},{16,18},{15,21},{9,21},{8,18},{5,18},{3,14},{5,12},{3,10},{5,6},{8,6},{9,3}};Polyline(dc,a,19);Ellipse(dc,9,9,15,15);}
 RestoreDC(dc,saved);DeleteObject(pen);
}
// Icons from the approved mock-up: leaf, crescent, balance, lightning, flame.
inline void profile_icon(HDC dc,int cx,int cy,int size,int index,COLORREF ink=fg){
 const int saved=SaveDC(dc);SetMapMode(dc,MM_ANISOTROPIC);SetWindowExtEx(dc,24,24,nullptr);SetViewportExtEx(dc,size,size,nullptr);SetViewportOrgEx(dc,cx-size/2,cy-size/2,nullptr);
 auto pen=CreatePen(PS_SOLID,2,ink);SelectObject(dc,pen);SelectObject(dc,GetStockObject(NULL_BRUSH));
 auto line=[&](int x,int y,int a,int b){MoveToEx(dc,x,y,nullptr);LineTo(dc,a,b);};
 auto curve=[&](int x,int y,std::initializer_list<POINT> p){MoveToEx(dc,x,y,nullptr);PolyBezierTo(dc,p.begin(),static_cast<DWORD>(p.size()));};
 if(index==0){curve(4,20,{{1,14},{5,7},{11,5},{15,4},{19,5},{22,2},{22,10},{19,18},{13,20},{9,22},{6,22},{4,20}});curve(3,23,{{6,16},{10,13},{16,10}});}
 else if(index==1){curve(20,15,{{18,21},{10,23},{5,18},{0,13},{4,4},{11,3},{8,8},{11,15},{16,16},{18,17},{19,16},{20,15}});}
 else if(index==2){line(12,3,12,21);line(5,21,19,21);line(3,6,21,6);line(5,6,1,15);line(5,6,9,15);curve(1,15,{{2,19},{8,19},{9,15}});line(19,6,15,15);line(19,6,23,15);curve(15,15,{{16,19},{22,19},{23,15}});}
 else if(index==3){POINT p[]={{13,2},{3,14},{10,14},{9,22},{21,10},{13,10},{13,2}};Polyline(dc,p,7);}
 else {curve(12,2,{{13,7},{18,8},{20,13},{25,22},{9,26},{5,18},{1,13},{6,9},{8,7},{7,12},{10,12},{12,9},{14,7},{13,4},{12,2}});curve(12,13,{{12,15},{17,17},{15,20},{14,22},{10,23},{9,20},{7,17},{10,15},{12,13}});}
 RestoreDC(dc,saved);DeleteObject(pen);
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
inline void attach(HWND h,const wchar_t* cls,DWORD style){if(lstrcmpiW(cls,L"Button")==0&&(style&BS_TYPEMASK)==BS_AUTOCHECKBOX){rounded_checkbox::attach(h);return;}UINT_PTR k=0;if(lstrcmpiW(cls,L"ComboBox")==0){k=Combo;SendMessageW(h,CB_SETITEMHEIGHT,-1,scale(h,25));SendMessageW(h,CB_SETITEMHEIGHT,0,scale(h,26));}else if(lstrcmpiW(cls,TRACKBAR_CLASSW)==0)k=Slider;else if(lstrcmpiW(cls,WC_TABCONTROLW)==0)k=Tabs;else if(lstrcmpiW(cls,L"Static")==0&&((style&SS_TYPEMASK)==SS_ETCHEDHORZ||(style&SS_TYPEMASK)==SS_ETCHEDVERT))k=Divider;else if(lstrcmpiW(cls,L"Edit")==0&&!(style&ES_MULTILINE))k=Edit;if(k){SetWindowSubclass(h,paint,k,0);if(k==Edit){SetWindowLongPtrW(h,GWL_EXSTYLE,GetWindowLongPtrW(h,GWL_EXSTYLE)&~WS_EX_CLIENTEDGE);SetWindowPos(h,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);}}}
}
