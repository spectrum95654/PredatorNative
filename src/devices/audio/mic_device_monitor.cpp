#include "predator/devices/audio.hpp"
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <wrl/client.h>
#include <atomic>
#include <stdexcept>
#include "audio_com.hpp"

using Microsoft::WRL::ComPtr;

namespace predator {
namespace {
class DeviceCallback final : public IMMNotificationClient {
    std::atomic<ULONG> refs_{1};
    std::atomic<HWND> receiver_;
    UINT message_;

public:
    DeviceCallback(HWND h, UINT m) : receiver_(h), message_(m) {}

    void disable() {
        receiver_.store(nullptr);
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **out) override {
        if (!out)
            return E_POINTER;
        *out = nullptr;
        if (id == __uuidof(IUnknown) || id == __uuidof(IMMNotificationClient)) {
            *out = static_cast<IMMNotificationClient *>(this);
            AddRef();
            return S_OK;
        }
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override {
        return ++refs_;
    }

    ULONG STDMETHODCALLTYPE Release() override {
        auto n = --refs_;
        if (!n)
            delete this;
        return n;
    }

    HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow flow, ERole role, LPCWSTR) override {
        if (flow == eCapture && role == eConsole) {
            auto h = receiver_.load();
            if (h)
                PostMessageW(h, message_, 0, 0);
        }
        return S_OK;
    }

    // Posted, not handled here: notification callbacks must not block.
    void arrived() {
        if (auto h = receiver_.load())
            PostMessageW(h, message_, 1, 0);
    }

    HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR) override {
        arrived();
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR) override {
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR, DWORD state) override {
        if (state == DEVICE_STATE_ACTIVE)
            arrived();
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY) override {
        return S_OK;
    }
};
}

struct MicDeviceMonitor::Impl {
    ComPtr<IMMDeviceEnumerator> en;
    ComPtr<DeviceCallback> cb;
    bool registered = false;

    ~Impl() {
        if (cb)
            cb->disable();
        if (registered)
            en->UnregisterEndpointNotificationCallback(cb.Get());
    }
};

MicDeviceMonitor::MicDeviceMonitor(HWND h, UINT msg) : impl_(std::make_unique<Impl>()) {
    if (!IsWindow(h) || msg < WM_APP || msg > 0xbfff)
        throw std::invalid_argument("Invalid receiver or private message");
    checked(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER,
                             IID_PPV_ARGS(impl_->en.GetAddressOf())));
    impl_->cb.Attach(new DeviceCallback(h, msg));
    checked(impl_->en->RegisterEndpointNotificationCallback(impl_->cb.Get()));
    impl_->registered = true;
}

MicDeviceMonitor::~MicDeviceMonitor() = default;
}
