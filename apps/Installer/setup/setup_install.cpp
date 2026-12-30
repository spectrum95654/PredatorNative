#include "setup_internal.hpp"

namespace setup_app {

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
}
