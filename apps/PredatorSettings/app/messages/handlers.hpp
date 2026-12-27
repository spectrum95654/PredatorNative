#pragma once
// Un manejador por tema; std::nullopt significa que el mensaje sigue en DefWindowProcW.
#include "app/app.hpp"
#include <optional>

namespace app::messages {
std::optional<LRESULT> on_header(HWND h, UINT msg, WPARAM w, LPARAM l);
std::optional<LRESULT> on_focus(HWND h, UINT msg, WPARAM w, LPARAM l);
std::optional<LRESULT> on_visibility(HWND h, UINT msg, WPARAM w, LPARAM l);
std::optional<LRESULT> on_services(HWND h, UINT msg, WPARAM w, LPARAM l);
std::optional<LRESULT> on_power_timers(HWND h, UINT msg, WPARAM w, LPARAM l);
std::optional<LRESULT> on_input(HWND h, UINT msg, WPARAM w, LPARAM l);
std::optional<LRESULT> on_commands(HWND h, UINT msg, WPARAM w, LPARAM l);
std::optional<LRESULT> on_drawing(HWND h, UINT msg, WPARAM w, LPARAM l);
std::optional<LRESULT> on_close(HWND h, UINT msg, WPARAM w, LPARAM l);
}
