#pragma once
#include "cpu_presets.hpp"

// Cada aplicación decide dónde guarda los ajustes de Energía CPU.
namespace cpu_store {
cpu_presets::Settings load();
void save(const cpu_presets::Settings &settings);
}
