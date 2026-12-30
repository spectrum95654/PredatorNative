#pragma once
#include "system_actions.hpp"

#include <vector>
#include <new>
#include <strsafe.h>
#include <cmath>
#include <optional>

namespace SystemActions {
namespace detail {
// Read actual database topology and available targets only on a physical key press.
LONG ReadDisplays(UINT32 flags, std::vector<DISPLAYCONFIG_PATH_INFO> &paths,
                  std::vector<DISPLAYCONFIG_MODE_INFO> &modes, DISPLAYCONFIG_TOPOLOGY_ID *topology);

bool IsInternal(DISPLAYCONFIG_VIDEO_OUTPUT_TECHNOLOGY t);
}
}
