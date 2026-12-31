#pragma once
#include "modes_model.hpp"
#include <string>

namespace modes {
// Aplica todo menos la iluminación (la hace la ventana principal). Se llama fuera del hilo de la
// interfaz. Devuelve un bit por cada campo que no se pudo aplicar.
unsigned apply(const modes_model::Mode &mode) noexcept;
std::wstring failure_text(unsigned failed);
} // namespace modes
