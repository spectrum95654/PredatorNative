#include "setup_internal.hpp"

namespace setup_app {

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
}
