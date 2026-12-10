#pragma once
#include <windows.h>
#include <commctrl.h>
#include "smooth_controls.hpp"

// Preserve the native BS_AUTOCHECKBOX control and its state, keyboard,
// accessibility, focus and notifications. Only the presentation changes.
namespace rounded_checkbox {
inline int scale(HWND h,int n) noexcept {const auto dpi=GetDpiForWindow(h);return MulDiv(n,dpi?dpi:96,96);}
inline void paint(HWND h,HDC dc) noexcept {
    RECT r{};if(!dc||!GetClientRect(h,&r))return;
    const int saved=SaveDC(dc);if(!saved)return;
    const bool enabled=IsWindowEnabled(h)!=FALSE;
    const bool checked=SendMessageW(h,BM_GETCHECK,0,0)==BST_CHECKED;
    const auto state=SendMessageW(h,BM_GETSTATE,0,0);
    HIGHCONTRASTW hc{};hc.cbSize=sizeof(hc);
    const bool contrast=SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0)&&(hc.dwFlags&HCF_HIGHCONTRASTON);
    const auto bg=GetSysColor(COLOR_WINDOW),fg=GetSysColor(enabled?COLOR_WINDOWTEXT:COLOR_GRAYTEXT);
    const COLORREF accent=contrast?GetSysColor(COLOR_HIGHLIGHT):RGB(0,120,215);
    const COLORREF border=contrast?fg:enabled?RGB(130,130,130):RGB(190,190,190);
    SelectObject(dc,GetStockObject(DC_BRUSH));SelectObject(dc,GetStockObject(DC_PEN));
    SetDCBrushColor(dc,bg);FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    const int size=scale(h,16),x=r.left+scale(h,1),y=(r.top+r.bottom-size)/2;
    SetDCBrushColor(dc,checked?(enabled?accent:GetSysColor(COLOR_GRAYTEXT)):bg);
    SetDCPenColor(dc,checked&&enabled?accent:border);
    if(!smooth_controls::checkbox(dc,x,y,size,checked,bg,checked?(enabled?accent:GetSysColor(COLOR_GRAYTEXT)):bg,checked&&enabled?accent:border,contrast?GetSysColor(COLOR_HIGHLIGHTTEXT):RGB(255,255,255))){
    RoundRect(dc,x,y,x+size,y+size,scale(h,6),scale(h,6));
    if(checked){
        auto pen=CreatePen(PS_SOLID,scale(h,2),contrast?GetSysColor(COLOR_HIGHLIGHTTEXT):RGB(255,255,255));
        if(pen){auto old=SelectObject(dc,pen);MoveToEx(dc,x+scale(h,4),y+scale(h,8),nullptr);LineTo(dc,x+scale(h,7),y+scale(h,11));LineTo(dc,x+scale(h,12),y+scale(h,5));SelectObject(dc,old);DeleteObject(pen);}
    }
    }
    RECT label=r;label.left=x+size+scale(h,7);
    wchar_t text[512]{};GetWindowTextW(h,text,512);
    if(auto font=SendMessageW(h,WM_GETFONT,0,0))SelectObject(dc,reinterpret_cast<HFONT>(font));
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,fg);
    const auto ui=SendMessageW(h,WM_QUERYUISTATE,0,0);
    DrawTextW(dc,text,-1,&label,DT_LEFT|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|((ui&UISF_HIDEACCEL)?DT_HIDEPREFIX:0));
    if((state&BST_FOCUS)&&!(ui&UISF_HIDEFOCUS)){
        RECT focus=label;DrawTextW(dc,text,-1,&focus,DT_SINGLELINE|DT_CALCRECT|DT_NOPREFIX);
        focus.top=y;focus.bottom=y+size;if(focus.right>r.right)focus.right=r.right;DrawFocusRect(dc,&focus);
    }
    RestoreDC(dc,saved);
}
inline LRESULT CALLBACK subclass(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR){
    if(m==WM_NCDESTROY){RemoveWindowSubclass(h,subclass,id);return DefSubclassProc(h,m,w,l);}
    if(m==WM_ERASEBKGND)return 1;
    if(m==WM_PAINT){PAINTSTRUCT ps{};auto dc=BeginPaint(h,&ps);paint(h,dc);EndPaint(h,&ps);return 0;}
    if(m==WM_PRINTCLIENT){paint(h,reinterpret_cast<HDC>(w));return 0;}
    const auto result=DefSubclassProc(h,m,w,l);
    switch(m){case BM_SETCHECK:case BM_SETSTATE:case WM_ENABLE:case WM_SETTEXT:case WM_SETFONT:
    case WM_SETFOCUS:case WM_KILLFOCUS:case WM_UPDATEUISTATE:case WM_SYSCOLORCHANGE:case WM_THEMECHANGED:
    case WM_SIZE:case WM_KEYDOWN:case WM_KEYUP:case WM_LBUTTONDOWN:case WM_LBUTTONUP:case WM_CAPTURECHANGED:
        if(IsWindow(h))InvalidateRect(h,nullptr,FALSE);break;}
    return result;
}
inline bool attach(HWND h) noexcept {return h&&SetWindowSubclass(h,subclass,1,0)!=FALSE;}
}
