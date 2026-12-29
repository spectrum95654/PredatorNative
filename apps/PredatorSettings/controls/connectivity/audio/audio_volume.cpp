#include "audio_internal.hpp"

namespace Audio {
HRESULT Session::Volume(int n) {
    if (!p || !p->output || n < 0 || n > 100)
        return E_INVALIDARG;
    auto hr = p->output->SetMasterVolumeLevelScalar(static_cast<float>(n) / 100, nullptr);
    if (SUCCEEDED(hr))
        hr = p->output->SetMute(FALSE, nullptr);
    return hr;
}

HRESULT Session::Mute(bool n) {
    return p && p->output ? p->output->SetMute(n, nullptr) : E_FAIL;
}

HRESULT Session::Mic(bool n) {
    if (!p || !p->input)
        return E_FAIL;
    try {
        return predator::set_default_microphone_muted(!n) ? S_OK : E_FAIL;
    } catch (...) {
        return E_FAIL;
    }
}
}
