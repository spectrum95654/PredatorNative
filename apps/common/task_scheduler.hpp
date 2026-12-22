#pragma once
#include <windows.h>
#include <taskschd.h>
#include <wrl/client.h>
#include <string>
#include <filesystem>

// Both clients initialize COM before calling these functions. Task names and
// policy are shared by the installer and the in-app startup switch.
namespace native_tasks {
enum class Kind { Hotkeys, RestoreRgb };
std::wstring user_sid();
Microsoft::WRL::ComPtr<IRegisteredTask> find(Kind kind);
bool enabled(Kind kind);
void configure(Kind kind, bool enable, const std::filesystem::path &executable);
void run(Kind kind);
void stop(Kind kind);
}
