#pragma once
#include <windows.h>
namespace ui_status {
inline constexpr UINT message=WM_APP+27;
inline void show(HWND h,const wchar_t* text){SendMessageW(GetAncestor(h,GA_ROOT),message,0,reinterpret_cast<LPARAM>(text));}
}
