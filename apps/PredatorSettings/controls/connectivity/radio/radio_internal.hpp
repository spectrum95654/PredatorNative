#pragma once
#include "radio.hpp"
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Devices.Radios.h>
#include <roapi.h>
#include <vector>

namespace Radios {
// The Windows SDK also declares ::Windows (roapi.h). Import only the
// projected C++/WinRT types to avoid ambiguous namespace resolution.
namespace RadioApi = ::winrt::Windows::Devices::Radios;
namespace Foundation = ::winrt::Windows::Foundation;
using RadioApi::Radio;
using RadioApi::RadioAccessStatus;
using RadioApi::RadioKind;
using RadioApi::RadioState;
using ::winrt::event_token;
using ::winrt::fire_and_forget;
using ::winrt::to_hresult;

struct State {
    struct Entry {
        Radio radio;
        event_token token;
    };

    HWND receiver{};
    UINT message{};
    WPARAM serial{};
    bool busy = true;
    HRESULT error = S_OK;
    std::vector<Entry> entries;
    Foundation::IAsyncInfo pending{nullptr};

    ~State() {
        if (pending) {
            try {
                pending.Cancel();
            } catch (...) {}
        }
        for (auto &e : entries) {
            try {
                e.radio.StateChanged(e.token);
            } catch (...) {}
        }
    }

    void Notify() const noexcept {
        PostMessageW(receiver, message, serial, 0);
    }

    int Read(bool bluetooth) const {
        bool off = false;
        try {
            for (auto &e : entries) {
                if (e.radio.Kind() != (bluetooth ? RadioKind::Bluetooth : RadioKind::WiFi))
                    continue;
                auto s = e.radio.State();
                if (s == RadioState::On)
                    return 1;
                if (s == RadioState::Off)
                    off = true;
            }
        } catch (...) {
            return -1;
        }
        return off ? 0 : -1;
    }
};

namespace detail {
fire_and_forget Enumerate(std::weak_ptr<State> weak);
fire_and_forget Change(std::weak_ptr<State> weak, bool bluetooth, bool enable);
}
}
