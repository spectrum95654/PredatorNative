#pragma once
namespace predator {
// Explicit one-shot MUX safety check, not a monitoring API.
// Caller supplies COM initialization and model/power/isolation guards.
bool nvidia_available_for_mux();
}
