#pragma once
#include <windows.h>
#include <optional>
#include <thread>

// Tema de Windows del usuario actual (no requiere administrador).
namespace windows_theme {
inline constexpr wchar_t key[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";

// true = oscuro. Sin valor si no se puede leer.
inline std::optional<bool> read_dark() noexcept {
    DWORD light = 1, size = sizeof(light);
    if (RegGetValueW(HKEY_CURRENT_USER, key, L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light,
                     &size) != ERROR_SUCCESS)
        return std::nullopt;
    return light == 0;
}

// Cambia aplicaciones y sistema, y avisa a las ventanas abiertas.
inline bool write(bool dark) {
    const DWORD light = dark ? 0 : 1;
    for (const wchar_t *name : {L"AppsUseLightTheme", L"SystemUsesLightTheme"})
        if (RegSetKeyValueW(HKEY_CURRENT_USER, key, name, REG_DWORD, &light, sizeof(light)) != ERROR_SUCCESS)
            return false;
    // En otro hilo: una ventana colgada no debe congelar la interfaz.
    std::thread([] {
        DWORD_PTR result = 0;
        SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0,
                            reinterpret_cast<LPARAM>(L"ImmersiveColorSet"), SMTO_ABORTIFHUNG, 2000, &result);
    }).detach();
    return true;
}
} // namespace windows_theme
