#include "predator/touchpad.hpp"
#include <windows.h>

namespace predator {
std::optional<bool> windows_touchpad_enabled() noexcept {
    // Win11 24H2 SPI_GETTOUCHPADPARAMETERS, documented V1 layout (11 DWORDs).
    // Using the explicit fixed-width ABI keeps older SDKs compatible.
    struct Parameters {
        DWORD version, contacts, legacy, system_flags, settings_flags, sensitivity, speed, feedback, force,
            right_width, right_height;
    };

    static_assert(sizeof(Parameters) == 44);
    Parameters p{};
    p.version = 1;
    if (!SystemParametersInfoW(0x00AE, sizeof(p), &p, 0) || !(p.system_flags & 1u))
        return {};
    return (p.system_flags & 8u) != 0;
}

std::optional<bool> touchpad_registry_reference() {
    DWORD value = 0, n = sizeof(value);
    auto e = RegGetValueW(HKEY_CURRENT_USER,
                          L"Software\\Microsoft\\Windows\\CurrentVersion\\PrecisionTouchPad\\Status",
                          L"Enabled", RRF_RT_REG_DWORD, nullptr, &value, &n);
    if (e != ERROR_SUCCESS || value > 1)
        return {};
    return value == 1;
}
}

#include "predator/wmi.hpp"
#include "predator/platform.hpp"
#include <atomic>
#include <stdexcept>

namespace predator {
namespace {
class TouchSink final : public IWbemObjectSink {
    std::atomic<ULONG> refs_{1};
    std::atomic<HWND> receiver_;
    UINT msg_;

public:
    TouchSink(HWND h, UINT m) : receiver_(h), msg_(m) {}

    void disable() noexcept {
        receiver_.store(nullptr);
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **out) override {
        if (!out)
            return E_POINTER;
        *out = nullptr;
        if (id == IID_IUnknown || id == IID_IWbemObjectSink) {
            *out = static_cast<IWbemObjectSink *>(this);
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

    HRESULT STDMETHODCALLTYPE Indicate(LONG count, IWbemClassObject **objects) override {
        for (LONG i = 0; i < count; ++i) {
            VARIANT v;
            VariantInit(&v);
            try {
                auto *o = objects[i];
                auto instance = wmi_text(o, L"InstanceName");
                if (SUCCEEDED(o->Get(L"EventDetail", 0, &v, nullptr, nullptr)) &&
                    v.vt == (VT_ARRAY | VT_UI1) && v.parray && SafeArrayGetDim(v.parray) == 1) {
                    LONG lo = 0, hi = 0;
                    if (SUCCEEDED(SafeArrayGetLBound(v.parray, 1, &lo)) &&
                        SUCCEEDED(SafeArrayGetUBound(v.parray, 1, &hi)) && hi - lo == 7) {
                        uint8_t b[8]{};
                        bool ok = true;
                        for (LONG j = 0; j < 8; ++j) {
                            LONG idx = lo + j;
                            if (FAILED(SafeArrayGetElement(v.parray, &idx, &b[j])))
                                ok = false;
                        }
                        if (ok) {
                            auto state = decode_touchpad_event(instance, b, 8);
                            auto h = receiver_.load();
                            if (state && h)
                                PostMessageW(h, msg_, *state ? 1 : 0, 0);
                        }
                    }
                }
            } catch (...) {}
            VariantClear(&v);
        }
        return WBEM_S_NO_ERROR;
    }

    HRESULT STDMETHODCALLTYPE SetStatus(LONG, HRESULT, BSTR, IWbemClassObject *) override {
        return WBEM_S_NO_ERROR;
    }
};
}

struct TouchpadMonitor::Impl {
    Wmi w{L"ROOT\\WMI"};
    ComPtr<TouchSink> sink;
    bool registered = false;

    ~Impl() {
        if (sink)
            sink->disable();
        if (registered)
            w.services()->CancelAsyncCall(sink.Get());
    }
};

TouchpadMonitor::TouchpadMonitor(HWND h, UINT msg) {
    if (!IsWindow(h) || msg < WM_APP || msg > 0xbfff)
        throw std::invalid_argument("Invalid touchpad receiver");
    impl_ = std::make_unique<Impl>();
    impl_->sink.Attach(new TouchSink(h, msg));
    BSTR lang = SysAllocString(L"WQL"), q = SysAllocString(L"SELECT * FROM APGeEvent");
    if (!lang || !q) {
        SysFreeString(lang);
        SysFreeString(q);
        throw std::bad_alloc();
    }
    auto hr = impl_->w.services()->ExecNotificationQueryAsync(lang, q, 0, nullptr, impl_->sink.Get());
    SysFreeString(lang);
    SysFreeString(q);
    hr_check(hr, "APGeEvent subscription");
    impl_->registered = true;
}

TouchpadMonitor::~TouchpadMonitor() = default;
}
