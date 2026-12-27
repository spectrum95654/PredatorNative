#include "advanced_audio.hpp"

namespace advanced_audio {

bool Signal::valid() const noexcept {
    return stop && wake && ready;
}

void Signal::notify() noexcept {
    if (wake)
        SetEvent(wake);
}

bool Callback::current() const noexcept {
    return !epoch || sig->epoch.load() == epoch;
}

HRESULT Callback::device() noexcept {
    sig->rebind = true;
    return changed();
}

Callback::Callback(std::shared_ptr<Signal> s, unsigned e) : sig(std::move(s)), epoch(e) {}

ULONG STDMETHODCALLTYPE Callback::AddRef() {
    return ++refs;
}

HRESULT STDMETHODCALLTYPE Callback::OnDisplayNameChanged(LPCWSTR, LPCGUID) {
    return changed();
}

HRESULT STDMETHODCALLTYPE Callback::OnIconPathChanged(LPCWSTR, LPCGUID) {
    return changed();
}

HRESULT STDMETHODCALLTYPE Callback::OnSimpleVolumeChanged(float, BOOL, LPCGUID) {
    return changed();
}

HRESULT STDMETHODCALLTYPE Callback::OnChannelVolumeChanged(DWORD, float[], DWORD, LPCGUID) {
    return changed();
}

HRESULT STDMETHODCALLTYPE Callback::OnGroupingParamChanged(LPCGUID, LPCGUID) {
    return changed();
}

HRESULT STDMETHODCALLTYPE Callback::OnStateChanged(AudioSessionState) {
    return changed();
}

HRESULT STDMETHODCALLTYPE Callback::OnNotify(PAUDIO_VOLUME_NOTIFICATION_DATA) {
    return changed();
}

HRESULT STDMETHODCALLTYPE Callback::OnDeviceStateChanged(LPCWSTR, DWORD) {
    return device();
}

HRESULT STDMETHODCALLTYPE Callback::OnDeviceAdded(LPCWSTR) {
    return device();
}

HRESULT STDMETHODCALLTYPE Callback::OnDeviceRemoved(LPCWSTR) {
    return device();
}

HRESULT STDMETHODCALLTYPE Callback::OnDefaultDeviceChanged(EDataFlow, ERole, LPCWSTR) {
    return device();
}

HRESULT STDMETHODCALLTYPE Callback::OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY) {
    sig->spatial_dirty = true;
    return changed();
}

int percent(float f) noexcept {
    return static_cast<int>(std::lround((std::clamp)(f, 0.f, 1.f) * 100));
}

Worker::Context::Context(std::shared_ptr<Signal> s) : sig(std::move(s)) {}

void Worker::attach(HWND h) {
    sig_->receiver = h;
    sig_->posted = false;
}

void Worker::detach() {
    sig_->receiver = nullptr;
}

Snapshot Worker::snapshot() {
    return sig_->snapshot();
}

void Worker::command(Command c) {
    sig_->command(std::move(c));
}

// A bounded initial wait solely to size the popup; all further updates use events.
void Worker::initial() {
    WaitForSingleObject(sig_->ready, 250);
}

Popup::Popup(HFONT f) : font(f) {
    worker.initial();
    data = worker.snapshot();
}

int Popup::px(int v) const {
    return gdi_engine::scale(v, dpi);
}

void Popup::set_position(HWND c, int value, bool writable) {
    gdi_engine::sync_native_slider(c, value, value >= 0, writable);
}

void Popup::invalidate_row(int i) {
    RECT r{bounds.left, bounds.top + px(130 + i * 56), bounds.right, bounds.top + px(130 + (i + 1) * 56)};
    InvalidateRect(window, &r, FALSE);
}

void Popup::invalidate_mic() {
    RECT r{bounds.right - px(53), bounds.top + px(44), bounds.right, bounds.top + px(70)};
    InvalidateRect(window, &r, FALSE);
}
}
