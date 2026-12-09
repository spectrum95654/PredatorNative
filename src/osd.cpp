#include "predator/osd.hpp"
#include "predator/resources.hpp"
#include <wincodec.h>
#include <wrl/client.h>
#include <stdexcept>
#include <limits>
namespace predator {namespace {
using Microsoft::WRL::ComPtr;
void check(HRESULT hr){if(FAILED(hr))throw std::runtime_error("WIC PNG decoding failed");}
LRESULT CALLBACK window_proc(HWND h,UINT m,WPARAM w,LPARAM l){switch(m){case WM_TIMER:if(w==1){auto deadline=static_cast<ULONGLONG>(GetWindowLongPtrW(h,GWLP_USERDATA));auto now=GetTickCount64();if(now>=deadline){KillTimer(h,1);ShowWindow(h,SW_HIDE);}else if(!SetTimer(h,1,static_cast<UINT>(deadline-now),nullptr)){KillTimer(h,1);ShowWindow(h,SW_HIDE);}return 0;}break;case WM_MOUSEACTIVATE:return MA_NOACTIVATE;case WM_NCHITTEST:return HTTRANSPARENT;}return DefWindowProcW(h,m,w,l);}
struct Dc {HDC h=CreateCompatibleDC(nullptr);~Dc(){if(h)DeleteDC(h);}};
struct Bitmap {HBITMAP h=nullptr;~Bitmap(){if(h)DeleteObject(h);}};
struct Selection {HDC dc;HGDIOBJ old;~Selection(){if(old&&old!=HGDI_ERROR)SelectObject(dc,old);}};
}
Osd::~Osd(){if(hwnd_)DestroyWindow(hwnd_);}
void Osd::hide() noexcept{if(hwnd_){KillTimer(hwnd_,1);ShowWindow(hwnd_,SW_HIDE);}}
bool Osd::visible() const noexcept{return hwnd_&&IsWindowVisible(hwnd_);}
void Osd::show(OsdState state,const std::filesystem::path& assets,UINT duration,UINT margin,HMONITOR monitor,UINT dpi){
 if(duration<100||duration>10000||(margin!=osd_proportional_margin&&margin>1000))throw std::invalid_argument("OSD duration/margin");
 hide();if(!dpi)dpi=GetDpiForSystem();auto file=osd_asset(assets,state,dpi);
 ComPtr<IWICImagingFactory> factory;check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(factory.GetAddressOf())));
 ComPtr<IWICBitmapDecoder> decoder;check(factory->CreateDecoderFromFilename(file.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,decoder.GetAddressOf()));
 ComPtr<IWICBitmapFrameDecode> frame;check(decoder->GetFrame(0,frame.GetAddressOf()));UINT w=0,h=0;check(frame->GetSize(&w,&h));if(!w||!h||w>2048||h>2048)throw std::runtime_error("Invalid OSD image dimensions");
 ComPtr<IWICFormatConverter> converter;check(factory->CreateFormatConverter(converter.GetAddressOf()));check(converter->Initialize(frame.Get(),GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
 BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=static_cast<LONG>(w);bi.bmiHeader.biHeight=-static_cast<LONG>(h);bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;void* pixels=nullptr;
 Dc dc;if(!dc.h)throw std::runtime_error("OSD DC failed");Bitmap bmp;bmp.h=CreateDIBSection(dc.h,&bi,DIB_RGB_COLORS,&pixels,nullptr,0);if(!bmp.h||!pixels)throw std::runtime_error("OSD bitmap failed");check(converter->CopyPixels(nullptr,w*4,w*h*4,static_cast<BYTE*>(pixels)));Selection selected{dc.h,SelectObject(dc.h,bmp.h)};if(!selected.old||selected.old==HGDI_ERROR)throw std::runtime_error("OSD SelectObject failed");
 if(!hwnd_){auto instance=GetModuleHandleW(nullptr);WNDCLASSW c{};c.lpfnWndProc=window_proc;c.hInstance=instance;c.lpszClassName=L"PredatorNative.Osd.v030";if(!RegisterClassW(&c)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)throw std::runtime_error("OSD class failed");hwnd_=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TOPMOST,c.lpszClassName,L"",WS_POPUP,0,0,0,0,nullptr,nullptr,instance,nullptr);if(!hwnd_)throw std::runtime_error("OSD window failed");}
 if(!monitor)monitor=MonitorFromPoint(POINT{0,0},MONITOR_DEFAULTTOPRIMARY);MONITORINFO mi{};mi.cbSize=sizeof(mi);if(!GetMonitorInfoW(monitor,&mi))throw std::runtime_error("Monitor info failed");auto pos=osd_position(mi.rcMonitor.left,mi.rcMonitor.top,mi.rcMonitor.right-mi.rcMonitor.left,mi.rcMonitor.bottom-mi.rcMonitor.top,static_cast<int>(w),margin);POINT dst{pos.x,pos.y},src{0,0};SIZE size{static_cast<LONG>(w),static_cast<LONG>(h)};BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
 if(!UpdateLayeredWindow(hwnd_,nullptr,&dst,&size,dc.h,&src,0,&blend,ULW_ALPHA))throw std::runtime_error("OSD layered window failed");SetWindowLongPtrW(hwnd_,GWLP_USERDATA,static_cast<LONG_PTR>(GetTickCount64()+duration));if(!SetTimer(hwnd_,1,duration,nullptr))throw std::runtime_error("OSD timer failed");if(!SetWindowPos(hwnd_,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW)){hide();throw std::runtime_error("OSD show failed");}
}
}
