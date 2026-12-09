#pragma once
#include "predator/memory_reference.hpp"
namespace predator {
// Historical reference only; no counters, system query, allocation or threads.
const std::array<MemoryStateReference,2>& memory_reference_states() noexcept;
}
