#include "hotkeys/turbo_oc/turbo_oc_logic.hpp"
#include <cstdlib>
#include <iostream>

using namespace turbo_oc;

#define check(x)                                                                                              \
    do {                                                                                                      \
        if (!(x)) {                                                                                           \
            std::cerr << "line " << __LINE__ << ": " #x "\n";                                                 \
            std::exit(1);                                                                                     \
        }                                                                                                     \
    } while (false)

namespace {
struct Fake {
    Offsets value{};
    unsigned writes = 0, reads = 0, ignored = 0; // ignored: subidas que "salen bien" sin aplicar
    bool cancel = false;

    Gpu gpu() {
        return {[this](Offsets v) {
                    ++writes;
                    if (v == boost && ignored)
                        --ignored;
                    else
                        value = v;
                    return true;
                },
                [this] {
                    ++reads;
                    return std::optional<Offsets>(value);
                },
                [this] { return !cancel; }};
    }
};
} // namespace

int main() {
    { // Switch apagado: nunca se toca la GPU.
        Fake f;
        Controller c;
        const auto g = f.gpu();
        c.update(false, {}, g);
        c.update(false, true, g);
        c.update(false, false, g);
        c.release(g);
        check(!f.writes && !f.reads);
    }
    { // Entrar y salir de Turbo; fuera sin OC puesto no hay accesos.
        Fake f;
        Controller c;
        const auto g = f.gpu();
        check(c.update(true, false, g) == Result::Done && !f.writes && f.reads == 1);
        check(c.update(true, true, g) == Result::Done && f.value == boost);
        check(c.update(true, false, g) == Result::Done && f.value == stock);
        const auto writes = f.writes, reads = f.reads;
        c.update(true, false, g);
        check(f.writes == writes && f.reads == reads);
    }
    { // Apagar el switch en Turbo.
        Fake f;
        Controller c;
        const auto g = f.gpu();
        c.update(true, true, g);
        c.update(false, true, g);
        check(f.value == stock);
    }
    { // No aplica a la primera: 0/0 y reintento.
        Fake f;
        f.ignored = 2;
        Controller c;
        check(c.update(true, true, f.gpu()) == Result::Done && f.value == boost && f.writes == 5);
    }
    { // Nunca aplica: se desiste en 0/0.
        Fake f;
        f.ignored = 99;
        Controller c;
        check(c.update(true, true, f.gpu()) == Result::ApplyFailed && f.value == stock);
    }
    { // Cambio de perfil a mitad de los reintentos.
        Fake f;
        f.ignored = 99;
        f.cancel = true;
        Controller c;
        check(c.update(true, true, f.gpu()) == Result::Cancelled && f.value == stock);
    }
    { // Arranque con el OC puesto fuera de Turbo: se quita.
        Fake f;
        f.value = boost;
        Controller c;
        c.update(true, false, f.gpu());
        check(f.value == stock);
    }
    { // Arranque en Turbo ya aplicado: no reescribe, pero lo quita al salir.
        Fake f;
        f.value = boost;
        Controller c;
        const auto g = f.gpu();
        c.update(true, true, g);
        check(!f.writes);
        c.release(g);
        check(f.value == stock);
    }
}
