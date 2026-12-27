#pragma once
// Declaraciones internas compartidas por los módulos de setup.
#include <GDINativeHost.hpp>
#include "../../common/ipc_names.hpp"
#include <windows.h>
#include <GDIRoundedCheckbox.hpp>
#include <GDIWindow.hpp>
#include <GDIGrid.hpp>
#include <GDIWidgets.hpp>
#include <GDIAction.hpp>
#include <GDIDialog.hpp>
#include <GDIToast.hpp>
#include <GDIList.hpp>
#include <GDIPredator.hpp>
#include <vector>
namespace rounded_checkbox = gdi_engine::rounded_checkbox;
#include "predator_version.hpp"
#include "../../common/task_scheduler.hpp"
#pragma comment(                                                                                             \
    linker,                                                                                                  \
    "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#include <shellapi.h>
#include <objbase.h>
#include <shlobj.h>
#include <wrl/client.h>
#include <filesystem>
#include <string>
#include <stdexcept>
#include <fstream>
#include <thread>
#include <array>
using Microsoft::WRL::ComPtr;
namespace fs = std::filesystem;

namespace setup_app {
inline constexpr wchar_t product[] = L"PredatorNative";
// Names used exclusively to locate and retire installations prior to 0.5.70.
inline constexpr wchar_t legacy_product[] = L"PredatorSense Native";
inline constexpr wchar_t legacy_reg[] =
    L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\PredatorSenseNative";
inline constexpr wchar_t regpath[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\PredatorNative";
inline constexpr wchar_t appname[] = L"PredatorNative.exe";
inline constexpr wchar_t setupname[] = L"PredatorNative_Setup_x64.exe";

struct Handle {
    HANDLE h{};

    ~Handle() {
        if (h && h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
    }
};

void check(HRESULT h, const char *msg);

void win(bool ok, const char *msg);

std::wstring known(REFKNOWNFOLDERID id);

fs::path self();

fs::path dest();

using native_tasks::Kind;

std::wstring sid();

Kind task_kind(bool rgb);

bool task_enabled(bool rgb);

void task(bool rgb, bool enabled);

void run_task(bool rgb);

std::wstring owner();

void verify_owner();

void reg();

void shortcut(const fs::path &p, bool create);

fs::path startmenu();

// Graceful shutdown: do not force-close a GUI with unsaved RGB preferences.
void stop_apps();

void payload();

void retire_legacy();

inline constexpr UINT stage_message = WM_APP + 99;
inline HWND setup_window{};

void stage(unsigned percent, const wchar_t *text);

void install(bool rgb, bool launch);

void uninstall();

inline std::wstring display_path;
inline HWND opts[2]{};
inline HFONT font{};
inline bool owns_font = false;
inline bool removing = false;
inline bool defaults[2]{true, true};
inline int result = 2;
inline std::thread operation;
inline std::string operation_error;
inline bool operation_ok = false;

std::wstring error_text(const char *s);

void error(HWND h, const char *s);

HWND ctl(HWND h, const wchar_t *c, const wchar_t *t, DWORD style, int x, int y, int w, int z, int id);

inline gdi_engine::WindowHeader header;
inline gdi_engine::FloatingNotice credits;
inline HWND log_view{}, progress{}, install_button{}, remove_button{}, close_button{};
inline HICON header_icon{};
inline std::vector<gdi_engine::LogRecord> records;
inline bool dark = false, operation_remove = false;
inline constexpr int remove_id = 200, theme_id = 201, credits_id = 202;

bool read_log(void *, int row, gdi_engine::LogRecord &rec) noexcept;

void log(gdi_engine::LogSeverity severity, const wchar_t *text);

HWND action(HWND h, int id, const wchar_t *label, gdi_engine::Action glyph, gdi_engine::ActionRole role,
            int x, int w);

void enabled(HWND h, bool value);

void show_credits(HWND h);

LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l);
}
