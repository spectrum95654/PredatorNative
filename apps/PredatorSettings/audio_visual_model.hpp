#pragma once
#include "controls/audio_display_model.hpp"
#include <GDIListModel.hpp>
#include <vector>
#include <string>

namespace audio_visual {
// Resolve session renewal at the application boundary. GDIEngine knows only
// unique visual keys, never COM instances, formats or cached audio values.
template <class Value>
bool plan(const std::vector<Value> &before, const std::vector<Value> &after, std::size_t anchor,
          std::size_t focus, gdi_engine::ListReconciliation &out) {
    auto matches = audio_display::match_sessions(before, after);
    std::vector<std::wstring> old_keys, new_keys;
    old_keys.reserve(before.size());
    new_keys.reserve(after.size());
    for (const auto &a : after)
        new_keys.push_back(a.id);
    for (std::size_t i = 0; i < before.size(); ++i)
        old_keys.push_back(matches[i] < after.size() ? after[matches[i]].id : before[i].id);
    return gdi_engine::reconcile_list_rows(old_keys, new_keys, out, anchor, focus);
}
}
