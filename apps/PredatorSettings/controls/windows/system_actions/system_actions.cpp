#include "system_actions_internal.hpp"

namespace SystemActions {
namespace detail {

// Read actual database topology and available targets only on a physical key press.
LONG ReadDisplays(UINT32 flags, std::vector<DISPLAYCONFIG_PATH_INFO> &paths,
                  std::vector<DISPLAYCONFIG_MODE_INFO> &modes, DISPLAYCONFIG_TOPOLOGY_ID *topology) {
    for (unsigned attempt = 0; attempt < 3; ++attempt) {
        UINT32 p = 0, m = 0;
        LONG rc = GetDisplayConfigBufferSizes(flags, &p, &m);
        if (rc != ERROR_SUCCESS)
            return rc;
        if (!p || !m)
            return ERROR_NOT_FOUND;
        paths.resize(p);
        modes.resize(m);
        rc = QueryDisplayConfig(flags, &p, paths.data(), &m, modes.data(), topology);
        if (rc == ERROR_INSUFFICIENT_BUFFER)
            continue;
        if (rc == ERROR_SUCCESS) {
            paths.resize(p);
            modes.resize(m);
        }
        return rc;
    }
    return ERROR_INSUFFICIENT_BUFFER;
}

bool IsInternal(DISPLAYCONFIG_VIDEO_OUTPUT_TECHNOLOGY t) {
    return t == DISPLAYCONFIG_OUTPUT_TECHNOLOGY_INTERNAL || t == DISPLAYCONFIG_OUTPUT_TECHNOLOGY_LVDS ||
           t == DISPLAYCONFIG_OUTPUT_TECHNOLOGY_DISPLAYPORT_EMBEDDED ||
           t == DISPLAYCONFIG_OUTPUT_TECHNOLOGY_UDI_EMBEDDED;
}
}
using namespace detail;


int Projection() {
    try {
        std::vector<DISPLAYCONFIG_PATH_INFO> p;
        std::vector<DISPLAYCONFIG_MODE_INFO> m;
        DISPLAYCONFIG_TOPOLOGY_ID t{};
        if (ReadDisplays(QDC_DATABASE_CURRENT, p, m, &t) != ERROR_SUCCESS)
            return -1;
        switch (t) {
        case DISPLAYCONFIG_TOPOLOGY_INTERNAL:
            return 0;
        case DISPLAYCONFIG_TOPOLOGY_CLONE:
            return 1;
        case DISPLAYCONFIG_TOPOLOGY_EXTEND:
            return 2;
        case DISPLAYCONFIG_TOPOLOGY_EXTERNAL:
            return 3;
        default:
            return -1;
        }
    } catch (...) {
        return -1;
    }
}

LONG SetProjection(int mode) {
    if (mode < 0 || mode > 3)
        return ERROR_INVALID_PARAMETER;
    try {
        std::vector<DISPLAYCONFIG_PATH_INFO> p;
        std::vector<DISPLAYCONFIG_MODE_INFO> m;
        auto rc = ReadDisplays(QDC_ALL_PATHS, p, m, nullptr);
        if (rc != ERROR_SUCCESS)
            return rc;
        bool external = false;
        for (auto &path : p)
            if (path.targetInfo.targetAvailable && !IsInternal(path.targetInfo.outputTechnology) &&
                path.targetInfo.outputTechnology != DISPLAYCONFIG_OUTPUT_TECHNOLOGY_OTHER)
                external = true;
        if (mode && !external)
            return ERROR_NOT_FOUND;
        const UINT32 flags[] = {SDC_TOPOLOGY_INTERNAL, SDC_TOPOLOGY_CLONE, SDC_TOPOLOGY_EXTEND,
                                SDC_TOPOLOGY_EXTERNAL};
        rc = SetDisplayConfig(0, nullptr, 0, nullptr, SDC_VALIDATE | flags[mode]);
        return rc == ERROR_SUCCESS ? SetDisplayConfig(0, nullptr, 0, nullptr, SDC_APPLY | flags[mode]) : rc;
    } catch (...) {
        return ERROR_NOT_ENOUGH_MEMORY;
    }
}
}
