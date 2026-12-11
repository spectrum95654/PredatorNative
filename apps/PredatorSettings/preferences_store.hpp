#pragma once
#include "preferences_model.hpp"
#include <windows.h>
#include <fstream>
#include <filesystem>
namespace preferences_store {
using preferences_model::Settings;
inline std::filesystem::path path(){DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",nullptr,0);if(!n)throw std::runtime_error("LOCALAPPDATA");std::wstring p(n,L'\0');DWORD len=GetEnvironmentVariableW(L"LOCALAPPDATA",p.data(),n);if(!len||len>=n)throw std::runtime_error("LOCALAPPDATA");p.resize(len);return std::filesystem::path(p)/L"PredatorNative"/L"settings.ini";}
// Short-lived interprocess lock. No polling, worker or permanently open handle.
class Lock {
 HANDLE h_{};
public:
 Lock(){h_=CreateMutexW(nullptr,FALSE,L"Local\\PredatorNative_Settings_v3");if(!h_)throw std::runtime_error("Settings mutex");auto r=WaitForSingleObject(h_,5000);if(r!=WAIT_OBJECT_0&&r!=WAIT_ABANDONED){CloseHandle(h_);throw std::runtime_error("Settings lock");}}
 ~Lock(){ReleaseMutex(h_);CloseHandle(h_);}Lock(const Lock&)=delete;Lock& operator=(const Lock&)=delete;
};
inline std::string read_text(const std::filesystem::path& p,size_t max=16384){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("Cannot read settings");std::string s(max+1,'\0');f.read(s.data(),static_cast<std::streamsize>(s.size()));if(f.bad()||static_cast<size_t>(f.gcount())>max)throw std::runtime_error("Settings read/size");s.resize(static_cast<size_t>(f.gcount()));return s;}
inline Settings read_settings(const std::filesystem::path& p){return preferences_model::decode(read_text(p));}
inline void write_unlocked(const std::filesystem::path& p,const Settings& s){auto content=preferences_model::encode(s);if(!p.parent_path().empty())std::filesystem::create_directories(p.parent_path());auto tmp=p;tmp+=L".tmp";try{std::ofstream out(tmp,std::ios::binary|std::ios::trunc);out<<content;out.close();if(!out||!MoveFileExW(tmp.c_str(),p.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Settings save");}catch(...){std::error_code ec;std::filesystem::remove(tmp,ec);throw;}}
inline Settings load_unlocked(){auto p=path();Settings s;try{s=read_settings(p);}catch(const std::runtime_error&){write_unlocked(p,s);return s;}catch(const std::invalid_argument&){write_unlocked(p,s);return s;}if(s.window){s.window.reset();write_unlocked(p,s);}return s;}
inline void write_changed(const Settings& before,const Settings& after){if(preferences_model::encode(before)!=preferences_model::encode(after))write_unlocked(path(),after);}
inline Settings load(){Lock l;return load_unlocked();}
inline void save_lighting(const rgb::Preferences& lighting){Lock l;auto s=load_unlocked();if(!rgb::preferences_changed(s.lighting,lighting))return;s.lighting=lighting;write_unlocked(path(),s);}
inline void save_hotkeys(hotkeys_model::Preferences p){Lock l;auto s=load_unlocked();auto next=s;next.hotkeys=p;write_changed(s,next);}
inline void save_thermal(const thermal_model::Settings& thermal){Lock l;auto s=load_unlocked();auto next=s;next.thermal=thermal;write_changed(s,next);}
// Reset RGB/hotkeys only; preserve thermal slots (including archives) and never store window coordinates.
inline void save_all(const Settings& s){Lock l;auto next=s;auto before=load_unlocked();next.thermal=before.thermal;next.window.reset();write_changed(before,next);}

}
