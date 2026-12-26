#include <GDINativeHost.hpp>
#include "../common/ipc_names.hpp"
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
#include "../common/task_scheduler.hpp"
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

namespace {
constexpr wchar_t product[] = L"PredatorNative";
// Names used exclusively to locate and retire installations prior to 0.5.70.
constexpr wchar_t legacy_product[] = L"PredatorSense Native";
constexpr wchar_t legacy_reg[] =
    L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\PredatorSenseNative";
constexpr wchar_t regpath[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\PredatorNative";
constexpr wchar_t appname[] = L"PredatorNative.exe";
constexpr wchar_t setupname[] = L"PredatorNative_Setup_x64.exe";

struct Handle {
    HANDLE h{};

    ~Handle() {
        if (h && h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
    }
};

void check(HRESULT h, const char *msg) {
    if (FAILED(h))
        throw std::runtime_error(msg);
}

void win(bool ok, const char *msg) {
    if (!ok)
        throw std::runtime_error(msg);
}

std::wstring known(REFKNOWNFOLDERID id) {
    PWSTR p{};
    check(SHGetKnownFolderPath(id, 0, nullptr, &p), "Carpeta de Windows");
    std::wstring r(p);
    CoTaskMemFree(p);
    return r;
}

fs::path self() {
    std::wstring s(32768, L'\0');
    auto n = GetModuleFileNameW(nullptr, s.data(), static_cast<DWORD>(s.size()));
    win(n && n < s.size(), "Ruta instalador");
    s.resize(n);
    return s;
}

fs::path dest() {
    return fs::path(known(FOLDERID_ProgramFiles)) / product;
}

using native_tasks::Kind;

std::wstring sid() {
    return native_tasks::user_sid();
}

Kind task_kind(bool rgb) {
    return rgb ? Kind::RestoreRgb : Kind::Hotkeys;
}

bool task_enabled(bool rgb) {
    return native_tasks::enabled(task_kind(rgb));
}

void task(bool rgb, bool enabled) {
    native_tasks::configure(task_kind(rgb), enabled, dest() / appname);
}

void run_task(bool rgb) {
    native_tasks::run(task_kind(rgb));
}

std::wstring owner() {
    wchar_t s[256]{};
    DWORD n = sizeof(s);
    auto r = RegGetValueW(HKEY_LOCAL_MACHINE, regpath, L"OwnerSid", RRF_RT_REG_SZ, nullptr, s, &n);
    if (r == ERROR_FILE_NOT_FOUND || r == ERROR_PATH_NOT_FOUND) {
        n = sizeof(s);
        r = RegGetValueW(HKEY_LOCAL_MACHINE, legacy_reg, L"OwnerSid", RRF_RT_REG_SZ, nullptr, s, &n);
    }
    if (r == ERROR_FILE_NOT_FOUND || r == ERROR_PATH_NOT_FOUND)
        return {};
    win(r == ERROR_SUCCESS, "Leer propietario");
    return s;
}

void verify_owner() {
    auto o = owner();
    win(o.empty() || o == sid(), "Use la misma cuenta administradora de la instalación");
}

void reg() {
    HKEY k{};
    win(RegCreateKeyExW(HKEY_LOCAL_MACHINE, regpath, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) ==
            ERROR_SUCCESS,
        "Registro desinstalador");
    auto set = [&](const wchar_t *n, const std::wstring &v) {
        return RegSetValueExW(k, n, 0, REG_SZ, reinterpret_cast<const BYTE *>(v.c_str()),
                              static_cast<DWORD>((v.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
    };
    bool ok = set(L"DisplayName", product) && set(L"DisplayVersion", PREDATOR_VERSION_W) &&
              set(L"Publisher", L"Abel Elias Ledo Amachi") && set(L"InstallLocation", dest().wstring()) &&
              set(L"DisplayIcon", (dest() / appname).wstring()) &&
              set(L"UninstallString", L"\"" + (dest() / setupname).wstring() + L"\" --uninstall") &&
              set(L"OwnerSid", sid());
    DWORD one = 1;
    ok = ok &&
         RegSetValueExW(k, L"NoModify", 0, REG_DWORD, reinterpret_cast<BYTE *>(&one), sizeof(one)) ==
             ERROR_SUCCESS &&
         RegSetValueExW(k, L"NoRepair", 0, REG_DWORD, reinterpret_cast<BYTE *>(&one), sizeof(one)) ==
             ERROR_SUCCESS;
    RegCloseKey(k);
    win(ok, "Registrar desinstalacion");
}

void shortcut(const fs::path &p, bool create) {
    if (!create) {
        std::error_code e;
        fs::remove(p, e);
        if (e)
            throw std::runtime_error("Eliminar acceso directo");
        return;
    }
    ComPtr<IShellLinkW> l;
    check(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(l.GetAddressOf())),
          "Acceso directo");
    check(l->SetPath((dest() / appname).c_str()), "Ruta acceso directo");
    check(l->SetWorkingDirectory(dest().c_str()), "Directorio acceso directo");
    ComPtr<IPersistFile> f;
    check(l.As(&f), "Persistencia acceso directo");
    check(f->Save(p.c_str(), TRUE), "Guardar acceso directo");
}

fs::path startmenu() {
    return fs::path(known(FOLDERID_Programs)) / L"PredatorNative.lnk";
}

// Graceful shutdown: do not force-close a GUI with unsaved RGB preferences.
void stop_apps() {
    Handle thermal{OpenEventW(EVENT_MODIFY_STATE, FALSE, predator_ipc::thermal_stop)};
    if (thermal.h)
        SetEvent(thermal.h);
    if (auto w = FindWindowW(predator_ipc::gui_window, nullptr))
        PostMessageW(w, WM_CLOSE, 0, 0);
    Handle e{OpenEventW(EVENT_MODIFY_STATE, FALSE, predator_ipc::hotkeys_stop)};
    if (e.h) {
        SetEvent(e.h);
        if (auto h = FindWindowW(predator_ipc::hotkeys_window, nullptr))
            PostMessageW(h, WM_CANCELMODE, 0, 0);
    }
    for (int i = 0; i < 100; ++i) {
        Handle a{OpenMutexW(SYNCHRONIZE, FALSE, predator_ipc::gui_gate)},
            b{OpenMutexW(SYNCHRONIZE, FALSE, predator_ipc::hotkeys_gate)};
        Handle c{OpenMutexW(SYNCHRONIZE, FALSE, predator_ipc::restore_gate)};
        Handle d{OpenMutexW(SYNCHRONIZE, FALSE, predator_ipc::thermal_gate)};
        if (!a.h && !b.h && !c.h && !d.h) {
            auto t = native_tasks::find(Kind::RestoreRgb);
            TASK_STATE state = TASK_STATE_UNKNOWN;
            if (t && FAILED(t->get_State(&state)))
                throw std::runtime_error("Estado de restauracion RGB");
            if (!t || (state != TASK_STATE_RUNNING && state != TASK_STATE_QUEUED))
                break;
        }
        if (i == 99)
            throw std::runtime_error("Cierre la ventana y el residente; vuelva a intentar");
        Sleep(100);
    }
}

void payload() {
    auto r = FindResourceW(nullptr, MAKEINTRESOURCEW(201), RT_RCDATA);
    win(r != nullptr, "Recurso ejecutable");
    auto h = LoadResource(nullptr, r);
    auto p = LockResource(h);
    auto n = SizeofResource(nullptr, r);
    win(p && n > 64, "Carga ejecutable");
    auto tmp = dest() / L"PredatorNative.new";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        f.write(static_cast<const char *>(p), n);
        f.close();
        win(bool(f), "Escribir ejecutable");
    }
    win(MoveFileExW(tmp.c_str(), (dest() / appname).c_str(),
                    MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH),
        "Sustituir ejecutable; cierre instancias restantes");
}

void retire_legacy() {
    auto folder = fs::path(known(FOLDERID_ProgramFiles)) / legacy_product;
    std::error_code ec;
    for (auto name :
         {L"PredatorSenseNative.exe", L"PredatorSenseNative_Setup_x64.exe", L"PredatorSenseNative.new"}) {
        fs::remove(folder / name, ec);
        if (ec)
            throw std::runtime_error("Retirar archivo anterior");
    }
    fs::remove(folder, ec);
    shortcut(fs::path(known(FOLDERID_Programs)) / L"PredatorSense Native.lnk", false);
    auto status = RegDeleteKeyW(HKEY_LOCAL_MACHINE, legacy_reg);
    win(status == ERROR_SUCCESS || status == ERROR_FILE_NOT_FOUND || status == ERROR_PATH_NOT_FOUND,
        "Retirar registro anterior");
}

constexpr UINT stage_message = WM_APP + 99;
HWND setup_window{};

void stage(unsigned percent, const wchar_t *text) {
    if (setup_window)
        PostMessageW(setup_window, stage_message, percent, reinterpret_cast<LPARAM>(text));
}

void install(bool rgb, bool launch) {
    stage(5, L"Verificando instalación y cerrando aplicaciones…");
    verify_owner();
    stop_apps();
    fs::create_directories(dest());
    stage(30, L"Copiando ejecutable…");
    payload();
    if (_wcsicmp(self().c_str(), (dest() / setupname).c_str()) != 0)
        fs::copy_file(self(), dest() / setupname, fs::copy_options::overwrite_existing);
    stage(55, L"Configurando registro y tareas…");
    reg();
    task(false, true);
    task(true, rgb);
    shortcut(startmenu(), true);
    retire_legacy();
    stage(85, L"Iniciando componentes…");
    if (rgb)
        run_task(true);
    run_task(false);
    if (launch) {
        auto r = ShellExecuteW(nullptr, L"open", (dest() / appname).c_str(), nullptr, dest().c_str(),
                               SW_SHOWNORMAL);
        win(reinterpret_cast<INT_PTR>(r) > 32, "Abrir aplicacion");
    }
}

void uninstall() {
    stage(5, L"Verificando instalación y cerrando aplicaciones…");
    verify_owner();
    stop_apps();
    stage(30, L"Eliminando tareas y acceso directo…");
    task(false, false);
    task(true, false);
    shortcut(startmenu(), false);
    stage(65, L"Eliminando archivos instalados…");
    std::error_code e;
    for (auto n : {appname, setupname, L"PredatorNative.new"}) {
        fs::remove(dest() / n, e);
        if (e)
            throw std::runtime_error("Eliminar archivo instalado");
    }
    fs::remove(dest(), e); // Never remove unknown files or user preferences.
    auto r = RegDeleteKeyW(HKEY_LOCAL_MACHINE, regpath);
    win(r == ERROR_SUCCESS || r == ERROR_FILE_NOT_FOUND, "Eliminar registro");
}

std::wstring display_path;
HWND opts[2]{};
HFONT font{};
bool owns_font = false;
bool removing = false;
bool defaults[2]{true, true};
int result = 2;
std::thread operation;
std::string operation_error;
bool operation_ok = false;

std::wstring error_text(const char *s) {
    for (UINT page : {CP_UTF8, CP_ACP}) {
        const DWORD flags = page == CP_UTF8 ? MB_ERR_INVALID_CHARS : 0;
        const int n = MultiByteToWideChar(page, flags, s, -1, nullptr, 0);
        if (n > 0) {
            std::wstring w(static_cast<size_t>(n), L'\0');
            if (MultiByteToWideChar(page, flags, s, -1, w.data(), n)) {
                w.resize(static_cast<size_t>(n - 1));
                return w;
            }
        }
    }
    return L"Error sin descripción";
}

void error(HWND h, const char *s) {
    auto message = L"No se completó la operación.\n" + error_text(s) +
                   L"\nPuede volver a ejecutar el instalador. Las preferencias se conservan.";
    gdi_engine::DialogConfig dialog;
    dialog.title = product;
    dialog.message = message.c_str();
    dialog.kind = gdi_engine::DialogKind::Error;
    dialog.accept = L"Aceptar";
    auto result = h && IsWindow(h) ? gdi_engine::show_dialog(h, dialog) : gdi_engine::DialogResult::Failed;
    if (result == gdi_engine::DialogResult::Failed)
        result = gdi_engine::show_standalone_dialog(dialog);
    if (result == gdi_engine::DialogResult::Failed) {
        OutputDebugStringW(message.c_str());
        OutputDebugStringW(L"\n");
    }
}

HWND ctl(HWND h, const wchar_t *c, const wchar_t *t, DWORD style, int x, int y, int w, int z, int id) {
    auto v = CreateWindowW(
        c, t, WS_CHILD | WS_VISIBLE | style, rounded_checkbox::scale(h, x), rounded_checkbox::scale(h, y),
        rounded_checkbox::scale(h, w), rounded_checkbox::scale(h, z), h,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
    win(v != nullptr, "Crear control");
    SendMessageW(v, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    if (lstrcmpiW(c, L"BUTTON") == 0 && (style & BS_TYPEMASK) == BS_AUTOCHECKBOX)
        rounded_checkbox::attach(v);
    return v;
}

gdi_engine::WindowHeader header;
gdi_engine::FloatingNotice credits;
HWND log_view{}, progress{}, install_button{}, remove_button{}, close_button{};
HICON header_icon{};
std::vector<gdi_engine::LogRecord> records;
bool dark = false, operation_remove = false;
constexpr int remove_id = 200, theme_id = 201, credits_id = 202;

bool read_log(void *, int row, gdi_engine::LogRecord &rec) noexcept {
    if (row < 0 || static_cast<size_t>(row) >= records.size())
        return false;
    rec = records[row];
    return true;
}

void log(gdi_engine::LogSeverity severity, const wchar_t *text) {
    gdi_engine::LogRecord r;
    r.severity = severity;
    SYSTEMTIME now{};
    GetLocalTime(&now);
    swprintf_s(r.time, L"%02u:%02u:%02u", now.wHour, now.wMinute, now.wSecond);
    wcsncpy_s(r.message, text, _TRUNCATE);
    records.push_back(r);
    if (log_view)
        gdi_engine::log_view_refresh(log_view, static_cast<int>(records.size()));
}

HWND action(HWND h, int id, const wchar_t *label, gdi_engine::Action glyph, gdi_engine::ActionRole role,
            int x, int w) {
    gdi_engine::ActionPresentation p;
    p.glyph = glyph;
    p.role = role;
    auto button = gdi_engine::create_action_button(h, id, label, p);
    win(button != nullptr, "Crear botón");
    gdi_engine::place(button, rounded_checkbox::scale(h, x), rounded_checkbox::scale(h, 419),
                      rounded_checkbox::scale(h, w), rounded_checkbox::scale(h, 32));
    SendMessageW(button, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    return button;
}

void enabled(HWND h, bool value) {
    EnableWindow(install_button, value && !removing);
    EnableWindow(remove_button, value && (removing || !owner().empty()));
    EnableWindow(close_button, value);
    for (auto c : opts)
        if (c)
            EnableWindow(c, value && !removing);
    header.set_enabled(2, value);
    header.set_enabled(3, value);
}

void show_credits(HWND h) {
    if (credits.visible()) {
        credits.close();
        return;
    }
    gdi_engine::FloatingNoticeConfig c;
    c.title = L"PredatorNative v" PREDATOR_VERSION_W;
    c.message = L"Abel Elias Ledo Amachi · Autor y desarrollador\nC++ / Win32 · x64 · GDIEngine";
    c.duration_ms = 0;
    c.position = gdi_engine::NoticePosition::Anchored;
    c.anchor = header.button(1);
    c.auto_width = true;
    c.auto_height = true;
    credits.show(h, c);
}

LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    LRESULT fr{};
    if (gdi_engine::window_frame_message(h, m, w, l, fr))
        return fr;
    try {
        switch (m) {
        case WM_CREATE: {
            setup_window = h;
            gdi_engine::set_window_theme(h, false);
            font = gdi_engine::create_font(GetDpiForSystem(), 12);
            owns_font = font != nullptr;
            win(font != nullptr, "Crear fuente");
            header_icon = static_cast<HICON>(
                LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(101), IMAGE_ICON, 22, 22, 0));
            const gdi_engine::HeaderButton buttons[] = {
                {theme_id, L"Tema", gdi_engine::HeaderCommand::Action,
                 [](HDC dc, RECT r, COLORREF a, COLORREF b, void *) {
                     gdi_engine::draw_list_glyph(
                         dc, dark ? gdi_engine::ListGlyph::Sun : gdi_engine::ListGlyph::Moon, r, a, b);
                 }},
                {credits_id, L"Créditos", gdi_engine::HeaderCommand::Action,
                 [](HDC dc, RECT r, COLORREF a, COLORREF b, void *) {
                     gdi_engine::draw_predator(dc, (r.left + r.right) / 2, (r.top + r.bottom) / 2,
                                               r.bottom - r.top, gdi_engine::PredatorGlyph::ActionInfo, a, b);
                 }},
                {0, L"Minimizar", gdi_engine::HeaderCommand::Minimize},
                {0, L"Cerrar", gdi_engine::HeaderCommand::Close}};
            gdi_engine::HeaderConfig c;
            c.title = L"PredatorNative";
            c.icon = header_icon;
            c.buttons = buttons;
            c.count = 4;
            win(header.create(h, c), "Crear cabecera");
            RECT client{};
            GetClientRect(h, &client);
            header.place(client.right, GetDpiForSystem());
            auto title = ctl(h, L"STATIC", L"Instalación y mantenimiento", 0, 16, 42, 686, 24,
                             0); // Regular, like the rest of the ecosystem.
            ctl(h, L"STATIC", L"PredatorNative v" PREDATOR_VERSION_W L" · Acer PHN16-73 · x64", 0, 16, 69,
                686, 20, 0);
            ctl(h, L"STATIC", display_path.c_str(), SS_ENDELLIPSIS, 16, 93, 686, 20, 0);
            progress = gdi_engine::create_progress(h, 203, 0, 100, 0);
            gdi_engine::place(progress, rounded_checkbox::scale(h, 16), rounded_checkbox::scale(h, 119),
                              rounded_checkbox::scale(h, 686), rounded_checkbox::scale(h, 8));
            ctl(h, L"STATIC", L"Registro de operaciones · selecciona filas y pulsa Ctrl+C para copiar", 0, 16,
                134, 686, 19, 0);
            log_view = gdi_engine::create_log_view(h, 204, 0, read_log, nullptr);
            win(log_view != nullptr, "Crear registro");
            gdi_engine::place(log_view, rounded_checkbox::scale(h, 16), rounded_checkbox::scale(h, 155),
                              rounded_checkbox::scale(h, 686), rounded_checkbox::scale(h, 193));
            SendMessageW(log_view, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
            gdi_engine::log_view_follow_tail(log_view, true);
            if (!removing) {
                const wchar_t *labels[] = {L"Restaurar iluminación al iniciar Windows",
                                           L"Abrir después de instalar"};
                for (int i = 0; i < 2; ++i) {
                    opts[i] = ctl(h, L"BUTTON", labels[i], BS_AUTOCHECKBOX | WS_TABSTOP, 16, 355 + i * 25,
                                  686, 24, 100 + i);
                    SendMessageW(opts[i], BM_SETCHECK, defaults[i] ? BST_CHECKED : BST_UNCHECKED, 0);
                }
            } else
                ctl(h, L"STATIC",
                    L"Se eliminarán las tareas y los archivos instalados. Las preferencias se conservan.", 0,
                    16, 365, 686, 24, 0);
            install_button = action(h, IDOK, L"Instalar / Actualizar", gdi_engine::Action::Accept,
                                    gdi_engine::ActionRole::Primary, 16, 160);
            remove_button = action(h, remove_id, L"Desinstalar", gdi_engine::Action::Delete,
                                   gdi_engine::ActionRole::Danger, 184, 132);
            close_button = action(h, IDCANCEL, L"Cerrar", gdi_engine::Action::Close,
                                  gdi_engine::ActionRole::Secondary, 606, 96);
            enabled(h, true);
            log(gdi_engine::LogSeverity::Info, L"Listo. Selecciona la operación que deseas realizar.");
            return 0;
        }
        case WM_SIZE:
            if (header.hwnd()) {
                RECT r{};
                GetClientRect(h, &r);
                header.place(r.right, GetDpiForSystem());
            }
            break;
        case WM_ERASEBKGND: {
            RECT r{};
            GetClientRect(h, &r);
            gdi_engine::fill(reinterpret_cast<HDC>(w), r, gdi_engine::theme_for_window(h).background);
            return 1;
        }
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN:
            return gdi_engine::native_control_colors(m, reinterpret_cast<HDC>(w), reinterpret_cast<HWND>(l));
        case stage_message:
            SendMessageW(progress, PBM_SETPOS, w, 0);
            log(gdi_engine::LogSeverity::Info, reinterpret_cast<const wchar_t *>(l));
            return 0;
        case WM_CLOSE:
            if (!operation.joinable())
                DestroyWindow(h);
            return 0;
        case WM_COMMAND: {
            if (HIWORD(w) != BN_CLICKED)
                break;
            const int id = LOWORD(w);
            if (id == IDCANCEL) {
                if (!operation.joinable())
                    DestroyWindow(h);
                return 0;
            }
            if (id == theme_id) {
                dark = !dark;
                gdi_engine::set_window_theme(h, dark);
                header.set_dark(dark);
                gdi_engine::apply_window_frame(h, dark);
                RedrawWindow(h, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
                return 0;
            }
            if (id == credits_id) {
                show_credits(h);
                return 0;
            }
            if ((id != IDOK && id != remove_id) || operation.joinable() || (id == IDOK && removing))
                break;
            operation_remove = id == remove_id;
            if (operation_remove && _wcsicmp(self().c_str(), (dest() / setupname).c_str()) == 0) {
                auto run = ShellExecuteW(h, L"open", self().c_str(), L"--uninstall", nullptr, SW_SHOWNORMAL);
                if (reinterpret_cast<INT_PTR>(run) > 32)
                    DestroyWindow(h);
                else
                    log(gdi_engine::LogSeverity::Error, L"No se pudo abrir el desinstalador protegido.");
                return 0;
            }
            std::array<bool, 2> choices{};
            if (!operation_remove)
                for (unsigned i = 0; i < choices.size(); ++i)
                    choices[i] = SendMessageW(opts[i], BM_GETCHECK, 0, 0) == BST_CHECKED;
            operation_error.clear();
            operation_ok = false;
            SendMessageW(progress, PBM_SETPOS, 0, 0);
            log(gdi_engine::LogSeverity::Info, operation_remove
                                                   ? L"Desinstalando PredatorNative…"
                                                   : L"Instalando / actualizando PredatorNative…");
            enabled(h, false);
            try {
                operation = std::thread([choices] {
                    try {
                        check(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED), "COM");
                        struct C {
                            ~C() {
                                CoUninitialize();
                            }
                        } com;
                        if (operation_remove)
                            uninstall();
                        else
                            install(choices[0], choices[1]);
                        operation_ok = true;
                    } catch (const std::exception &e) {
                        operation_error = e.what();
                    } catch (...) {
                        operation_error = "Error desconocido";
                    }
                });
            } catch (const std::exception &e) {
                enabled(h, true);
                log(gdi_engine::LogSeverity::Error, error_text(e.what()).c_str());
            }
            return 0;
        }
        case WM_DESTROY:
            setup_window = nullptr;
            credits.close();
            PostQuitMessage(0);
            return 0;
        }
    } catch (const std::exception &e) {
        if (m == WM_CREATE)
            return -1;
        log(gdi_engine::LogSeverity::Error, error_text(e.what()).c_str());
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR, int) {
    try {
        SetProcessDPIAware();
        INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_STANDARD_CLASSES};
        InitCommonControlsEx(&icc);
        check(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED), "COM");

        struct C {
            ~C() {
                CoUninitialize();
            }
        } com;

        verify_owner();
        int argc{};
        auto argv = CommandLineToArgvW(GetCommandLineW(), &argc);
        win(argv != nullptr, "Argumentos");
        std::wstring mode = argc > 1 ? argv[1] : L"";
        DWORD parent = argc == 3 ? wcstoul(argv[2], nullptr, 10) : 0;
        LocalFree(argv);
        if (mode == L"--uninstall" && argc == 2) {
            GUID g{};
            check(CoCreateGuid(&g), "Identificador temporal");
            wchar_t guid[40]{};
            win(StringFromGUID2(g, guid, 40) > 0, "Identificador temporal");
            auto tmp =
                fs::path(known(FOLDERID_ProgramFiles)) / (std::wstring(L"PredatorNative.Uninstall-") + guid);
            win(fs::create_directory(tmp), "Crear temporal protegido");
            auto copy = tmp / setupname;
            fs::copy_file(self(), copy);
            auto args = L"--uninstall-copy " + std::to_wstring(GetCurrentProcessId());
            SHELLEXECUTEINFOW si{};
            si.cbSize = sizeof(si);
            si.lpFile = copy.c_str();
            si.lpParameters = args.c_str();
            si.nShow = SW_SHOWNORMAL;
            win(ShellExecuteExW(&si) != FALSE, "Abrir desinstalador");
            return 0;
        }
        if (mode == L"--uninstall-copy" && argc == 3 && parent) {
            auto p = self();
            win(p.parent_path().parent_path() == fs::path(known(FOLDERID_ProgramFiles)) &&
                    p.parent_path().filename().wstring().rfind(L"PredatorNative.Uninstall-", 0) == 0,
                "Ruta desinstalador temporal");
            Handle previous{OpenProcess(SYNCHRONIZE, FALSE, parent)};
            if (previous.h)
                win(WaitForSingleObject(previous.h, 10000) == WAIT_OBJECT_0, "Cerrar instalador anterior");
            removing = true;
        } else
            win(argc == 1, "Argumentos invalidos");
        Handle gate{CreateMutexW(nullptr, FALSE, L"Global\\PredatorNative.Setup")};
        auto last = GetLastError();
        win(gate.h && last != ERROR_ALREADY_EXISTS, "Otra instalacion en curso");
        display_path = dest().wstring();
        if (!removing && !owner().empty()) {
            defaults[0] = task_enabled(true);
        }
        WNDCLASSW wc{};
        wc.hInstance = inst;
        wc.lpfnWndProc = proc;
        wc.lpszClassName = L"PredatorNative.Setup";
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(101));
        wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
        win(RegisterClassW(&wc) != 0, "Ventana instalador");
        // Siempre centrado en el área de trabajo del monitor donde está el cursor.
        const int width = MulDiv(720, GetDpiForSystem(), 96), height = MulDiv(466, GetDpiForSystem(), 96);
        POINT cursor{};
        GetCursorPos(&cursor);
        MONITORINFO monitor{};
        monitor.cbSize = sizeof(monitor);
        win(GetMonitorInfoW(MonitorFromPoint(cursor, MONITOR_DEFAULTTOPRIMARY), &monitor) != FALSE,
            "Información del monitor");
        const RECT &work = monitor.rcWork;
        const int left = work.left + (work.right - work.left - width) / 2;
        const int top = work.top + (work.bottom - work.top - height) / 2;
        auto h = CreateWindowW(wc.lpszClassName,
                               removing ? L"Desinstalar PredatorNative" : L"Instalar PredatorNative",
                               WS_POPUP | WS_BORDER | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN,
                               left, top, width, height, nullptr, nullptr, inst, nullptr);
        if (!h && owns_font) {
            DeleteObject(font);
            font = nullptr;
            owns_font = false;
        }
        win(h != nullptr, "Crear ventana");
        gdi_engine::apply_window_frame(h, false);
        ShowWindow(h, SW_SHOW);
        MSG msg{};
        for (;;) {
            HANDLE handle = operation.joinable() ? operation.native_handle() : nullptr;
            DWORD count = handle ? 1u : 0u;
            auto wait = MsgWaitForMultipleObjectsEx(count, handle ? &handle : nullptr, INFINITE, QS_ALLINPUT,
                                                    MWMO_INPUTAVAILABLE);
            if (count && wait == WAIT_OBJECT_0) {
                operation.join();
                MSG stage_msg{};
                while (PeekMessageW(&stage_msg, h, stage_message, stage_message, PM_REMOVE))
                    DispatchMessageW(&stage_msg);
                if (operation_ok) {
                    SendMessageW(progress, PBM_SETPOS, 100, 0);
                    log(gdi_engine::LogSeverity::Success,
                        operation_remove ? L"Desinstalación completada. Las preferencias se conservan."
                                         : L"Instalación / actualización completada.");
                    result = 0;
                } else {
                    log(gdi_engine::LogSeverity::Error, error_text(operation_error.c_str()).c_str());
                }
                enabled(h, true);
                if (removing && operation_ok)
                    EnableWindow(remove_button, FALSE);
                continue;
            }
            if (wait != WAIT_OBJECT_0 + count) {
                if (operation.joinable())
                    operation.join();
                break;
            }
            if (!PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
                continue;
            if (msg.message == WM_QUIT) {
                if (operation.joinable())
                    operation.join();
                break;
            }
            if (!IsDialogMessageW(h, &msg)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
        if (header_icon)
            DestroyIcon(header_icon);
        if (owns_font) {
            DeleteObject(font);
            font = nullptr;
            owns_font = false;
        }
        if (removing) {
            auto p = self();
            if (p.parent_path().parent_path() == fs::path(known(FOLDERID_ProgramFiles)) &&
                p.parent_path().filename().wstring().rfind(L"PredatorNative.Uninstall-", 0) == 0) {
                MoveFileExW(p.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
                MoveFileExW(p.parent_path().c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
            }
        }
        return result;
    } catch (const std::exception &e) {
        error(nullptr, e.what());
        return 2;
    }
}
