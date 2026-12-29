#include "audio_internal.hpp"

namespace Audio {
namespace detail {

HRESULT Callback::Send(LPARAM kind) noexcept {
    PostMessageW(target, message, serial, kind);
    return S_OK;
}

Callback::Callback(HWND h, UINT m, WPARAM s) : target(h), message(m), serial(s) {}

HRESULT STDMETHODCALLTYPE Callback::QueryInterface(REFIID iid, void **out) {
    if (!out)
        return E_POINTER;
    *out = nullptr;
    if (iid == IID_IUnknown || iid == __uuidof(IAudioEndpointVolumeCallback))
        *out = static_cast<IAudioEndpointVolumeCallback *>(this);
    else if (iid == __uuidof(IMMNotificationClient))
        *out = static_cast<IMMNotificationClient *>(this);
    else
        return E_NOINTERFACE;
    AddRef();
    return S_OK;
}

ULONG STDMETHODCALLTYPE Callback::AddRef() {
    return ++refs;
}

ULONG STDMETHODCALLTYPE Callback::Release() {
    auto n = --refs;
    if (!n)
        delete this;
    return n;
}

HRESULT STDMETHODCALLTYPE Callback::OnNotify(PAUDIO_VOLUME_NOTIFICATION_DATA) {
    return Send(0);
}

HRESULT STDMETHODCALLTYPE Callback::OnDeviceStateChanged(LPCWSTR, DWORD) {
    return Send(1);
}

HRESULT STDMETHODCALLTYPE Callback::OnDeviceAdded(LPCWSTR) {
    return Send(1);
}

HRESULT STDMETHODCALLTYPE Callback::OnDeviceRemoved(LPCWSTR) {
    return Send(1);
}

HRESULT STDMETHODCALLTYPE Callback::OnDefaultDeviceChanged(EDataFlow, ERole, LPCWSTR) {
    return Send(1);
}

HRESULT STDMETHODCALLTYPE Callback::OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY key) {
    return Send(key.pid == deviceFormat.pid && IsEqualGUID(key.fmtid, deviceFormat.fmtid) ? 2 : 1);
}
}
}
