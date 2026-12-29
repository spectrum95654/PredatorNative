#pragma once
#include <functional>
#include <optional>

// Decisiones del overclock de Turbo. Sin Windows ni NVML, para poder probarlas.
namespace turbo_oc {
inline constexpr int core_mhz = 100, memory_mhz = 200;
inline constexpr unsigned attempts = 3;

struct Offsets {
    int core = 0, memory = 0;
    constexpr bool operator==(const Offsets &o) const noexcept {
        return core == o.core && memory == o.memory;
    }
};
inline constexpr Offsets stock{}, boost{core_mhz, memory_mhz};

struct Gpu {
    std::function<bool(Offsets)> write;
    std::function<std::optional<Offsets>()> read;
    std::function<bool()> pause; // false: cambió la petición o el residente se detiene
};

enum class Result { Done, Cancelled, ApplyFailed, RemoveFailed };

class Controller {
    // Unsure: se escribió algo y no está confirmado.
    enum class State { Off, On, Unsure };
    State state = State::Off;
    bool checked = false; // lectura única del arranque

public:
    // Sin OC puesto y sin nada que aplicar no se lee ni se escribe.
    Result update(bool enabled, std::optional<bool> turbo, const Gpu &gpu);
    // Al detener el residente o cerrar sesión.
    void release(const Gpu &gpu);
};
} // namespace turbo_oc
