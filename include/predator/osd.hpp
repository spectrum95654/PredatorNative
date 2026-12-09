#pragma once
#include "predator/osd_protocol.hpp"
#include <windows.h>
#include <filesystem>
namespace predator {
// Same UI thread, initialized COM and message pump required. No resident thread.
class Osd {
 HWND hwnd_=nullptr;
public:
 Osd()=default;~Osd();Osd(const Osd&)=delete;Osd& operator=(const Osd&)=delete;
 void show(OsdState state,const std::filesystem::path& assets,UINT duration_ms=osd_reference_duration_ms,UINT top_margin_px=osd_proportional_margin,HMONITOR monitor=nullptr,UINT dpi=0);
 void hide() noexcept;bool visible() const noexcept;
};
}
