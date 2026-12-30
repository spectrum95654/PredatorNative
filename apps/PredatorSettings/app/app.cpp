#include "app.hpp"

namespace app {

bool Ui::busy() const noexcept {
    return work != Work::Idle || settings_panel::busy();
}

UiUpdate::UiUpdate() {
    ui.updating = true;
}

UiUpdate::~UiUpdate() {
    ui.updating = old;
}

ModalDialog::ModalDialog() {
    ui.modal_dialog = true;
}

ModalDialog::~ModalDialog() {
    ui.modal_dialog = false;
}

Handle::~Handle() {
    if (h)
        CloseHandle(h);
}
}
