#include "color_picker.hpp"
#include "color_picker_ids.h"
#include "color_picker_model.hpp"
#include <commctrl.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <memory>
#include <stdexcept>
#include <cwchar>

namespace color_picker {
namespace {
using namespace model;
constexpr int width=320,height=180,hue_width=360;
struct State {
 HWND dialog{};
 LedColor color{};
 Hsv value{};
 bool updating=false,valid=true;
 int cached_hue=-1;
 std::array<unsigned,width*height> spectrum{};
 std::array<unsigned,hue_width> strip{};
};
State* state(HWND h) noexcept {return reinterpret_cast<State*>(GetWindowLongPtrW(h,DWLP_USER));}
COLORREF native(LedColor c) noexcept {return RGB(c.r,c.g,c.b);}
void invalidate(State& s,int id) noexcept {InvalidateRect(GetDlgItem(s.dialog,id),nullptr,FALSE);}
void validation(State& s,bool ok) noexcept {
 s.valid=ok;
 EnableWindow(GetDlgItem(s.dialog,IDOK),ok?TRUE:FALSE);
 SetDlgItemTextW(s.dialog,IDC_PICK_ERROR,ok?L"":L"HEX: 6 digitos; RGB: 0 a 255.");
}
void sync(State& s,int source=0) noexcept {
 s.updating=true;
 wchar_t b[8]{};
 if(source!=IDC_PICK_HEX){swprintf_s(b,L"%02X%02X%02X",unsigned(s.color.r),unsigned(s.color.g),unsigned(s.color.b));SetDlgItemTextW(s.dialog,IDC_PICK_HEX,b);}
 const unsigned values[]={s.color.r,s.color.g,s.color.b};
 for(int i=0;i<3;++i)if(source!=IDC_PICK_RED+i)SetDlgItemInt(s.dialog,IDC_PICK_RED+i,values[i],FALSE);
 s.updating=false;
 validation(s,true);
 for(int id:{IDC_PICK_SPECTRUM,IDC_PICK_HUE,IDC_PICK_PREVIEW})invalidate(s,id);
}
void set_color(State& s,LedColor c,int source=0) noexcept {
 s.color=c;s.value=hsv(c,s.value.h);sync(s,source);
}
void set_hsv(State& s,Hsv x) noexcept {
 const Hsv next{hue(x.h),unit(x.s),unit(x.v)};
 if(s.valid&&next.h==s.value.h&&next.s==s.value.s&&next.v==s.value.v)return;
 s.value=next;s.color=rgb(s.value);sync(s);
}
std::wstring_view field(HWND h,int id,wchar_t (&b)[9]) noexcept {
 const auto n=GetDlgItemTextW(h,id,b,9);return {b,static_cast<size_t>(n)};
}
void changed(State& s,int id) noexcept {
 if(s.updating)return;
 wchar_t b[9]{};
 if(id==IDC_PICK_HEX){auto c=hex(field(s.dialog,id,b));if(c)set_color(s,*c,id);else validation(s,false);return;}
 auto r=component(field(s.dialog,IDC_PICK_RED,b));auto g=component(field(s.dialog,IDC_PICK_GREEN,b));auto bl=component(field(s.dialog,IDC_PICK_BLUE,b));
 if(r&&g&&bl){s.color={static_cast<unsigned char>(*r),static_cast<unsigned char>(*g),static_cast<unsigned char>(*bl)};s.value=hsv(s.color,s.value.h);
  // Preserve all RGB edits (including caret); update only HEX and preview.
  s.updating=true;swprintf_s(b,L"%02X%02X%02X",*r,*g,*bl);SetDlgItemTextW(s.dialog,IDC_PICK_HEX,b);s.updating=false;validation(s,true);
  for(int i:{IDC_PICK_SPECTRUM,IDC_PICK_HUE,IDC_PICK_PREVIEW})invalidate(s,i);
 }else validation(s,false);
}
void dib(HDC dc,RECT r,int w,int h,const unsigned* data) noexcept {
 BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=w;bi.bmiHeader.biHeight=-h;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
 SetStretchBltMode(dc,COLORONCOLOR);
 StretchDIBits(dc,r.left,r.top,r.right-r.left,r.bottom-r.top,0,0,w,h,data,&bi,DIB_RGB_COLORS,SRCCOPY);
}
void spectrum(State& s) noexcept {
 const int h=static_cast<int>(std::lround(s.value.h))%360;
 if(h==s.cached_hue)return;
 const auto pure=rgb({static_cast<double>(h),1,1});
 for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x)s.spectrum[y*width+x]=spectrum_pixel(pure,x,y,width,height);
 s.cached_hue=h;
}
void marker(HDC dc,int x,int y,int radius,bool bar,RECT r) noexcept {
 SelectObject(dc,GetStockObject(NULL_BRUSH));
 SelectObject(dc,GetStockObject(BLACK_PEN));
 if(bar)Rectangle(dc,x-radius,r.top,x+radius+1,r.bottom);else Ellipse(dc,x-radius,y-radius,x+radius+1,y+radius+1);
 SelectObject(dc,GetStockObject(WHITE_PEN));--radius;
 if(bar)Rectangle(dc,x-radius,r.top+1,x+radius+1,r.bottom-1);else Ellipse(dc,x-radius,y-radius,x+radius+1,y+radius+1);
}
void swatch(HDC dc,RECT r,LedColor c) noexcept {
 FillRect(dc,&r,GetSysColorBrush(COLOR_WINDOW));
 SelectObject(dc,GetStockObject(DC_BRUSH));SelectObject(dc,GetStockObject(DC_PEN));
 SetDCBrushColor(dc,native(c));SetDCPenColor(dc,GetSysColor(COLOR_3DSHADOW));
 RoundRect(dc,r.left+1,r.top+1,r.right-1,r.bottom-1,6,6);
}
void draw(State& s,const DRAWITEMSTRUCT& d) noexcept {
 const int saved=SaveDC(d.hDC);if(!saved)return;
 RECT r=d.rcItem;const int w=static_cast<int>(r.right-r.left),h=static_cast<int>(r.bottom-r.top);
 if(w<=0||h<=0){RestoreDC(d.hDC,saved);return;}
 if(d.CtlID==IDC_PICK_SPECTRUM){spectrum(s);dib(d.hDC,r,width,height,s.spectrum.data());
  const int x=static_cast<int>(r.left)+static_cast<int>(std::lround(s.value.s*(w-1))),y=static_cast<int>(r.top)+static_cast<int>(std::lround((1-s.value.v)*(h-1)));
  marker(d.hDC,x,y,6,false,r);
 }else if(d.CtlID==IDC_PICK_HUE){dib(d.hDC,r,hue_width,1,s.strip.data());
  const int x=static_cast<int>(r.left)+static_cast<int>(std::lround(s.value.h/359.999*(w-1)));marker(d.hDC,x,static_cast<int>(r.top),4,true,r);
 }else if(d.CtlID==IDC_PICK_PREVIEW)swatch(d.hDC,r,s.color);
 else if(d.CtlID>=IDC_PICK_PALETTE&&d.CtlID<IDC_PICK_PALETTE+palette.size())swatch(d.hDC,r,unpack(palette[d.CtlID-IDC_PICK_PALETTE]));
 if(GetFocus()==d.hwndItem||(d.itemState&ODS_FOCUS)){InflateRect(&r,-2,-2);DrawFocusRect(d.hDC,&r);}
 RestoreDC(d.hDC,saved);
}
void pointer(State& s,HWND h,int x,int y,bool strip) noexcept {
 RECT r{};GetClientRect(h,&r);
 const auto fx=unit(static_cast<double>(x)/std::max(1,static_cast<int>(r.right)-1));
 const auto fy=unit(static_cast<double>(y)/std::max(1,static_cast<int>(r.bottom)-1));
 auto v=s.value;if(strip)v.h=fx*359.999;else{v.s=fx;v.v=1-fy;}set_hsv(s,v);
}
LRESULT CALLBACK picker_control(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR data) {
 auto& s=*reinterpret_cast<State*>(data);const bool strip=id==IDC_PICK_HUE;
 switch(msg){
 case WM_GETDLGCODE:return DLGC_WANTARROWS;
 case WM_SETCURSOR:if(LOWORD(l)==HTCLIENT){SetCursor(LoadCursorW(nullptr,IDC_CROSS));return TRUE;}break;
 case WM_LBUTTONDOWN:SetFocus(h);SetCapture(h);pointer(s,h,GET_X_LPARAM(l),GET_Y_LPARAM(l),strip);return 0;
 case WM_MOUSEMOVE:if(GetCapture()==h&&(w&MK_LBUTTON))pointer(s,h,GET_X_LPARAM(l),GET_Y_LPARAM(l),strip);return 0;
 case WM_LBUTTONUP:if(GetCapture()==h){pointer(s,h,GET_X_LPARAM(l),GET_Y_LPARAM(l),strip);ReleaseCapture();}return 0;
 case WM_KEYDOWN:{auto v=s.value;const double step=(GetKeyState(VK_SHIFT)&0x8000)?0.1:0.01;
  if(strip){if(w==VK_LEFT||w==VK_DOWN)v.h-=step*100;else if(w==VK_RIGHT||w==VK_UP)v.h+=step*100;else break;}
  else{if(w==VK_LEFT)v.s-=step;else if(w==VK_RIGHT)v.s+=step;else if(w==VK_UP)v.v+=step;else if(w==VK_DOWN)v.v-=step;else break;}
  set_hsv(s,v);return 0;}
 case WM_SETFOCUS:case WM_KILLFOCUS:InvalidateRect(h,nullptr,FALSE);break;
 case WM_NCDESTROY:RemoveWindowSubclass(h,picker_control,id);break;
 }
 return DefSubclassProc(h,msg,w,l);
}
void center(HWND h,HWND owner) noexcept {
 RECT r{},p{};if(!GetWindowRect(h,&r)||!GetWindowRect(owner,&p))return;
 MONITORINFO mi{};mi.cbSize=sizeof(mi);if(!GetMonitorInfoW(MonitorFromWindow(owner,MONITOR_DEFAULTTONEAREST),&mi))return;
 const int w=static_cast<int>(r.right-r.left),ht=static_cast<int>(r.bottom-r.top);
 const int left=static_cast<int>(mi.rcWork.left),top=static_cast<int>(mi.rcWork.top);
 const int right=static_cast<int>(mi.rcWork.right),bottom=static_cast<int>(mi.rcWork.bottom);
 const int x=std::clamp(static_cast<int>(p.left+(p.right-p.left-w)/2),left,std::max(left,right-w));
 const int y=std::clamp(static_cast<int>(p.top+(p.bottom-p.top-ht)/2),top,std::max(top,bottom-ht));
 SetWindowPos(h,nullptr,x,y,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
}
INT_PTR CALLBACK dialog_proc(HWND h,UINT msg,WPARAM w,LPARAM l) {
 if(msg==WM_INITDIALOG){
  auto& s=*reinterpret_cast<State*>(l);s.dialog=h;SetWindowLongPtrW(h,DWLP_USER,l);s.updating=true;
  SendDlgItemMessageW(h,IDC_PICK_HEX,EM_SETLIMITTEXT,7,0);
  for(int i=0;i<3;++i)SendDlgItemMessageW(h,IDC_PICK_RED+i,EM_SETLIMITTEXT,3,0);
  for(int id:{IDC_PICK_SPECTRUM,IDC_PICK_HUE})if(!SetWindowSubclass(GetDlgItem(h,id),picker_control,static_cast<UINT_PTR>(id),reinterpret_cast<DWORD_PTR>(&s))){EndDialog(h,-1);return TRUE;}
  for(int i=0;i<hue_width;++i)s.strip[static_cast<size_t>(i)]=pixel(rgb({static_cast<double>(i),1,1}));
  s.value=hsv(s.color);sync(s);
  const DWM_WINDOW_CORNER_PREFERENCE corner=DWMWCP_ROUND;(void)DwmSetWindowAttribute(h,DWMWA_WINDOW_CORNER_PREFERENCE,&corner,sizeof(corner));
  center(h,GetWindow(h,GW_OWNER));return TRUE;
 }
 auto s=state(h);if(!s)return FALSE;
 switch(msg){
 case WM_CTLCOLORDLG:return reinterpret_cast<INT_PTR>(GetSysColorBrush(COLOR_WINDOW));
 case WM_CTLCOLORSTATIC:{auto dc=reinterpret_cast<HDC>(w);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,GetSysColor(COLOR_WINDOWTEXT));return reinterpret_cast<INT_PTR>(GetSysColorBrush(COLOR_WINDOW));}
 case WM_DRAWITEM:if(l){draw(*s,*reinterpret_cast<const DRAWITEMSTRUCT*>(l));return TRUE;}break;
 case WM_COMMAND:{const int id=LOWORD(w),code=HIWORD(w);
  if(id==IDOK){if(s->valid)EndDialog(h,IDOK);return TRUE;}
  if(id==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
  if(code==EN_CHANGE&&id>=IDC_PICK_HEX&&id<=IDC_PICK_BLUE){changed(*s,id);return TRUE;}
  if(code==BN_CLICKED&&id>=IDC_PICK_PALETTE&&id<IDC_PICK_PALETTE+static_cast<int>(palette.size())){set_color(*s,unpack(palette[static_cast<size_t>(id-IDC_PICK_PALETTE)]));return TRUE;}
  break;}
 case WM_CLOSE:EndDialog(h,IDCANCEL);return TRUE;
 }
 return FALSE;
}
}
std::optional<predator::LedColor> choose(HWND owner,predator::LedColor initial){
 auto s=std::make_unique<State>();s->color=initial;
 const auto result=DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(IDD_COLOR_PICKER),owner,dialog_proc,reinterpret_cast<LPARAM>(s.get()));
 if(result==-1)throw std::runtime_error("Cannot open color picker");
 if(result==IDOK)return s->color;
 return std::nullopt;
}
}
