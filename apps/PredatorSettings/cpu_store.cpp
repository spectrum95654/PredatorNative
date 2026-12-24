#include "cpu_store.hpp"
#include "preferences_store.hpp"

namespace cpu_store {
cpu_presets::Settings load() {
    return preferences_store::load().cpu;
}

void save(const cpu_presets::Settings &settings) {
    preferences_store::save_cpu(settings);
}
} // namespace cpu_store
