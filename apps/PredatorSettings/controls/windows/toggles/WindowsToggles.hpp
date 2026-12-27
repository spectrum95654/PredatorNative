#pragma once
#include <windows.h>
#include "controls/windows/modes/night_light_model.hpp"
#include "controls/windows/modes/energy_saver_model.hpp"

namespace windows_toggles {
inline constexpr GUID energy_status = {
    0x550e8400, 0xe29b, 0x41d4, {0xa7, 0x16, 0x44, 0x66, 0x55, 0x44, 0, 0}};
inline constexpr wchar_t energy_key[] = L"SYSTEM\\CurrentControlSet\\Control\\Power";

int energy_preference() noexcept;

bool energy_build_supported() noexcept;

// Private API: exact x64 signature tested by TestEnergySaver.ps1.
using PublishEnergy = LONG(NTAPI *)(ULONGLONG, const void *, const void *, ULONG, const void *);

PublishEnergy energy_writer() noexcept;

bool publish_energy(PublishEnergy publish, int desired, LONG &status) noexcept;

inline constexpr wchar_t state_key[] =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\CloudStore\\Store\\DefaultAccount\\Current\\default$windows.data.bluelightreduction.bluelightreductionstate\\windows.data.bluelightreduction.bluelightreductionstate";
inline constexpr wchar_t cloud_key[] =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\CloudStore\\Store\\DefaultAccount\\Cloud\\default$windows.data.bluelightreduction.bluelightreductionstate\\windows.data.bluelightreduction.bluelightreductionstate";

std::optional<night_light_model::Bytes> read(HKEY key);

std::optional<night_light_model::Bytes> read(const wchar_t *path);

int night_state();

// Private schema: strict parser, no writes to intensity, schedule or Cloud records.
// Runtime validation on actual Windows is still required; never report success on failure.
bool toggle_night();

// One asynchronous registry notification while visible. No resident thread/polling.
struct RegistryWatch {
    HKEY key{};
    HANDLE event{}, wait{};
    HWND target{};
    UINT message{};
    WPARAM serial{};

    static VOID CALLBACK callback(PVOID p, BOOLEAN);

    bool arm();

    void open(HWND h, UINT m, WPARAM g, HKEY root, const wchar_t *path);

    void close();

    ~RegistryWatch();
};
}
