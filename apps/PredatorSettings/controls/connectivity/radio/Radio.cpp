#include "radio_internal.hpp"

namespace Radios {
using detail::Change;
using detail::Enumerate;

namespace {
bool initialized = false;
}

Session::~Session() {
    Close();
}

void Session::Open(HWND h, UINT message, WPARAM serial) {
    Close();
    try {
        p = std::make_shared<State>();
        p->receiver = h;
        p->message = message;
        p->serial = serial;
        if (!initialized) {
            const HRESULT hr = RoInitialize(RO_INIT_SINGLETHREADED);
            if (FAILED(hr)) {
                p->error = hr;
                p->busy = false;
                return;
            }
            initialized = true;
        }
        Enumerate(p);
    } catch (...) {
        if (p) {
            p->error = static_cast<HRESULT>(to_hresult());
            p->busy = false;
        }
    }
}

void Session::Close() {
    p.reset();
}

int Session::Read(bool bluetooth) const {
    return p ? p->Read(bluetooth) : -1;
}

bool Session::Busy() const {
    return p && p->busy;
}

HRESULT Session::Error() const {
    return p ? p->error : E_FAIL;
}

void Session::Toggle(bool bluetooth) {
    if (!p || p->busy)
        return;
    int state = p->Read(bluetooth);
    if (state < 0)
        return;
    p->busy = true;
    p->error = S_OK;
    Change(p, bluetooth, state == 0);
}

void Shutdown() {
    if (initialized) {
        RoUninitialize();
        initialized = false;
    }
}
}
