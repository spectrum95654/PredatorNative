#include "../../system_info.hpp"

namespace system_info {

// Panel name and HDR of the internal screen (first active one otherwise).
// Returns its GDI device name so the resolution describes the same screen.
std::wstring screen(Info &s) {
    UINT32 paths = 0, modes = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &paths, &modes) != ERROR_SUCCESS || !paths)
        return {};
    std::vector<DISPLAYCONFIG_PATH_INFO> path(paths);
    std::vector<DISPLAYCONFIG_MODE_INFO> mode(modes);
    if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &paths, path.data(), &modes, mode.data(), nullptr) !=
            ERROR_SUCCESS ||
        !paths)
        return {};
    size_t pick = 0;
    for (size_t i = 0; i < paths; ++i) {
        const auto tech = path[i].targetInfo.outputTechnology;
        if (tech == DISPLAYCONFIG_OUTPUT_TECHNOLOGY_INTERNAL ||
            tech == DISPLAYCONFIG_OUTPUT_TECHNOLOGY_DISPLAYPORT_EMBEDDED)
            pick = i;
    }
    const auto &p = path[pick];
    DISPLAYCONFIG_TARGET_DEVICE_NAME target{};
    target.header = {DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME, sizeof(target), p.targetInfo.adapterId,
                     p.targetInfo.id};
    if (DisplayConfigGetDeviceInfo(&target.header) == ERROR_SUCCESS) {
        s.panel = target.monitorFriendlyDeviceName;
        if (s.panel.empty() && target.flags.edidIdsValid) {
            // EDID codes: byte-swapped three-letter PNP maker and a product number.
            const unsigned id = target.edidManufactureId, m = ((id >> 8) | (id << 8)) & 0xffffu;
            const wchar_t maker[4] = {wchar_t(L'A' - 1 + ((m >> 10) & 31)), wchar_t(L'A' - 1 + ((m >> 5) & 31)),
                                      wchar_t(L'A' - 1 + (m & 31)), 0};
            wchar_t code[16]{};
            swprintf_s(code, L"%ls %04X", maker, unsigned(target.edidProductCodeId));
            s.panel = code;
        }
    }
    DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO color{};
    color.header = {DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO, sizeof(color), p.targetInfo.adapterId,
                    p.targetInfo.id};
    if (DisplayConfigGetDeviceInfo(&color.header) == ERROR_SUCCESS)
        s.hdr = (color.value & 1u) ? L"Compatible" : L"No compatible";
    DISPLAYCONFIG_SOURCE_DEVICE_NAME source{};
    source.header = {DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, sizeof(source), p.sourceInfo.adapterId,
                     p.sourceInfo.id};
    if (DisplayConfigGetDeviceInfo(&source.header) == ERROR_SUCCESS)
        return source.viewGdiDeviceName;
    return {};
}
} // namespace system_info
