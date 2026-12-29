#include "predator/devices/audio.hpp"
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <wrl/client.h>
#include <atomic>
#include <stdexcept>
#include <vector>
#include "audio_com.hpp"

namespace predator {
namespace {
using Microsoft::WRL::ComPtr;


ComPtr<IAudioEndpointVolume> endpoint() {
    ComPtr<IMMDeviceEnumerator> en;
    checked(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER,
                             IID_PPV_ARGS(en.GetAddressOf())));
    ComPtr<IMMDevice> dev;
    checked(en->GetDefaultAudioEndpoint(eCapture, eConsole, dev.GetAddressOf()));
    ComPtr<IAudioEndpointVolume> v;
    checked(dev->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_INPROC_SERVER, nullptr,
                          reinterpret_cast<void **>(v.GetAddressOf())));
    return v;
}

std::wstring endpoint_name(IMMDevice *dev) {
    // PKEY_Device_FriendlyName
    const PROPERTYKEY key{{0xa45c254e, 0xdf1c, 0x4efd, {0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}}, 14};
    std::wstring name = L"micrófono sin nombre";
    ComPtr<IPropertyStore> store;
    if (SUCCEEDED(dev->OpenPropertyStore(STGM_READ, store.GetAddressOf()))) {
        PROPVARIANT value;
        PropVariantInit(&value);
        if (SUCCEEDED(store->GetValue(key, &value)) && value.vt == VT_LPWSTR && value.pwszVal)
            name = value.pwszVal;
        PropVariantClear(&value);
    }
    return name;
}

struct Capture {
    ComPtr<IMMDevice> device;
    ComPtr<IAudioEndpointVolume> volume;
};

std::vector<Capture> capture_endpoints() {
    ComPtr<IMMDeviceEnumerator> en;
    checked(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER,
                             IID_PPV_ARGS(en.GetAddressOf())));
    ComPtr<IMMDeviceCollection> list;
    checked(en->EnumAudioEndpoints(eCapture, DEVICE_STATE_ACTIVE, list.GetAddressOf()));
    UINT count = 0;
    checked(list->GetCount(&count));
    std::vector<Capture> result;
    for (UINT i = 0; i < count; ++i) {
        ComPtr<IMMDevice> dev;
        ComPtr<IAudioEndpointVolume> v;
        // A device that vanishes during the enumeration is skipped.
        if (SUCCEEDED(list->Item(i, dev.GetAddressOf())) &&
            SUCCEEDED(dev->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_INPROC_SERVER, nullptr,
                                    reinterpret_cast<void **>(v.GetAddressOf()))))
            result.push_back({dev, v});
    }
    return result;
}

class Callback final : public IAudioEndpointVolumeCallback {
    std::atomic<ULONG> refs_{1};
    std::atomic<HWND> receiver_;
    const UINT message_;
    std::atomic<int> last_;

public:
    Callback(HWND h, UINT m, bool initial) : receiver_(h), message_(m), last_(initial ? 1 : 0) {}

    void disable() {
        receiver_.store(nullptr);
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **out) override {
        if (!out)
            return E_POINTER;
        *out = nullptr;
        if (id == __uuidof(IUnknown) || id == __uuidof(IAudioEndpointVolumeCallback)) {
            *out = static_cast<IAudioEndpointVolumeCallback *>(this);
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

    HRESULT STDMETHODCALLTYPE OnNotify(PAUDIO_VOLUME_NOTIFICATION_DATA data) override {
        if (!data)
            return E_POINTER;
        int mute = data->bMuted ? 1 : 0;
        if (last_.exchange(mute) != mute) {
            auto h = receiver_.load();
            if (h)
                PostMessageW(h, message_, static_cast<WPARAM>(mute), 0);
        }
        return S_OK;
    }
};
}

bool default_microphone_muted() {
    BOOL muted = FALSE;
    checked(endpoint()->GetMute(&muted));
    return muted != FALSE;
}

bool set_all_microphones_muted(bool muted, std::wstring *failed) {
    const auto list = capture_endpoints();
    bool applied = !list.empty();
    for (const auto &[device, v] : list) {
        BOOL observed = FALSE;
        if (SUCCEEDED(v->GetMute(&observed)) && (observed != FALSE) == muted)
            continue;
        if (FAILED(v->SetMute(muted ? TRUE : FALSE, nullptr)) || FAILED(v->GetMute(&observed)) ||
            (observed != FALSE) != muted) {
            applied = false;
            if (failed)
                *failed += (failed->empty() ? L"" : L", ") + endpoint_name(device.Get());
        }
    }
    return applied;
}

struct MicMuteMonitor::Impl {
    ComPtr<IAudioEndpointVolume> volume;
    ComPtr<Callback> callback;
    bool registered = false;

    ~Impl() {
        if (callback)
            callback->disable();
        if (registered)
            volume->UnregisterControlChangeNotify(callback.Get());
    }
};

MicMuteMonitor::MicMuteMonitor(HWND receiver, UINT message) : impl_(std::make_unique<Impl>()) {
    if (!IsWindow(receiver) || message < WM_APP || message > 0xbfff)
        throw std::invalid_argument("Invalid receiver or private message");
    impl_->volume = endpoint();
    BOOL initial = FALSE;
    checked(impl_->volume->GetMute(&initial));
    impl_->callback.Attach(new Callback(receiver, message, initial != FALSE));
    checked(impl_->volume->RegisterControlChangeNotify(impl_->callback.Get()));
    impl_->registered = true;
}

MicMuteMonitor::~MicMuteMonitor() = default;
}
