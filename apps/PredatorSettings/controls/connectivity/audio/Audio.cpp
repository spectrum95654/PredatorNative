#include "audio_internal.hpp"

namespace Audio {
void Session::Impl::Unbind() {
    if (output && outputNotify)
        output->UnregisterControlChangeNotify(callback);
    if (input && inputNotify)
        input->UnregisterControlChangeNotify(callback);
    outputNotify = inputNotify = false;
    output.Reset();
    input.Reset();
}

Session::Impl::~Impl() {
    Unbind();
    if (enumerator && deviceNotify)
        enumerator->UnregisterEndpointNotificationCallback(callback);
    enumerator.Reset();
    if (callback)
        callback->Release();
    if (com)
        CoUninitialize();
}

bool Session::Impl::Bind(EDataFlow flow, ComPtr<IAudioEndpointVolume> &target, bool &notify,
          std::wstring *id) {
    ComPtr<IMMDevice> dev;
    if (FAILED(enumerator->GetDefaultAudioEndpoint(flow, flow == eCapture ? eConsole : eMultimedia,
                                                   dev.GetAddressOf())))
        return false;
    if (id)
        *id = Id(dev.Get());
    if (FAILED(dev->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_INPROC_SERVER, nullptr,
                             reinterpret_cast<void **>(target.GetAddressOf()))))
        return false; // The resident PredatorNative Runtime owns the microphone mute subscription.
    notify = flow == eRender && SUCCEEDED(target->RegisterControlChangeNotify(callback));
    return true;
}

Session::Session() = default;
Session::~Session() = default;

bool Session::Open(HWND h, UINT message, WPARAM serial) {
    Close();
    try {
        auto next = std::make_unique<Impl>();
        if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)))
            return false;
        next->com = true;
        if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER,
                                    IID_PPV_ARGS(next->enumerator.GetAddressOf()))))
            return false;
        next->callback = new (std::nothrow) Callback(h, message, serial);
        if (!next->callback)
            return false;
        next->deviceNotify =
            SUCCEEDED(next->enumerator->RegisterEndpointNotificationCallback(next->callback));
        p = std::move(next);
        return RefreshDevices();
    } catch (...) {
        Close();
        return false;
    }
}

void Session::Close() {
    p.reset();
}
}
