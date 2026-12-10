#pragma once
#include <windows.h>
#include <commdlg.h>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <cwchar>
namespace preference_dialog {
inline std::optional<std::filesystem::path> choose(HWND owner,bool save,const wchar_t* name){
 wchar_t path[32768]{};if(save)wcscpy_s(path,name);
 OPENFILENAMEW d{};d.lStructSize=sizeof(d);d.hwndOwner=owner;d.lpstrFile=path;d.nMaxFile=static_cast<DWORD>(sizeof(path)/sizeof(path[0]));
 d.lpstrFilter=L"Preferencias INI (*.ini)\0*.ini\0Todos los archivos (*.*)\0*.*\0";d.lpstrDefExt=L"ini";
 d.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|OFN_HIDEREADONLY|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
 struct Module{HMODULE value;~Module(){if(value)FreeLibrary(value);}} dll{LoadLibraryExW(L"comdlg32.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32)};
 if(!dll.value)throw std::runtime_error("Cannot load system file dialog");
 using Choose=BOOL (WINAPI*)(LPOPENFILENAMEW);using Error=DWORD (WINAPI*)();
 auto pick=reinterpret_cast<Choose>(GetProcAddress(dll.value,save?"GetSaveFileNameW":"GetOpenFileNameW"));auto error=reinterpret_cast<Error>(GetProcAddress(dll.value,"CommDlgExtendedError"));
 if(!pick||!error)throw std::runtime_error("Missing system file dialog export");
 if(pick(&d))return std::filesystem::path(path);if(error())throw std::runtime_error("Preferences file dialog");return {};
}
inline bool same_file(const std::filesystem::path& a,const std::filesystem::path& b){std::error_code ec;return std::filesystem::equivalent(a,b,ec)||_wcsicmp(std::filesystem::absolute(a).lexically_normal().c_str(),std::filesystem::absolute(b).lexically_normal().c_str())==0;}
}
