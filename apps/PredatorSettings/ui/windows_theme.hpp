#pragma once
#include <windows.h>
#include <optional>
#include <thread>

// Tema de Windows del usuario actual (no requiere administrador).
namespace windows_theme {
inline constexpr wchar_t key[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";

// true = oscuro. Sin valor si no se puede leer.
std::optional<bool> read_dark() noexcept;

// Cambia aplicaciones y sistema, y avisa a las ventanas abiertas.
bool write(bool dark);
} // namespace windows_theme
