#include "settings_internal.hpp"

namespace settings_panel {
namespace detail {

bool Ui::busy() const noexcept {
    return worker.joinable();
}
}
}
