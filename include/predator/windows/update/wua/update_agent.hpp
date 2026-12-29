#pragma once

#include "predator/windows/update/update_model.hpp"
#include <atomic>
#include <vector>

namespace predator::windows_update::wua {

// Each call owns its COM session and must run on a worker thread.
Result run(const std::vector<Update> &targets, bool desired_hidden, std::atomic_bool &cancel);

} // namespace predator::windows_update::wua
