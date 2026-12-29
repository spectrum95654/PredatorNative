#include "audio_internal.hpp"

namespace Audio {
bool Session::RefreshDevices() {
    if (!p)
        return false;
    try {
        p->format = {};
        p->Unbind();
        auto enumerate = [&](EDataFlow flow, auto &endpoint, bool &notify, auto &devices, int &selected) {
            devices.clear();
            selected = -1;
            std::wstring current;
            p->Bind(flow, endpoint, notify, &current);
            ComPtr<IMMDeviceCollection> list;
            if (FAILED(p->enumerator->EnumAudioEndpoints(flow, DEVICE_STATE_ACTIVE, list.GetAddressOf())))
                return false;
            UINT count = 0;
            if (FAILED(list->GetCount(&count)))
                return false;
            for (UINT i = 0; i < count; ++i) {
                ComPtr<IMMDevice> dev;
                if (FAILED(list->Item(i, dev.GetAddressOf())))
                    continue;
                auto id = Id(dev.Get());
                if (id.empty())
                    continue;
                auto name = Name(dev.Get());
                if (name.empty())
                    name = L"Dispositivo de audio";
                if (id == current)
                    selected = static_cast<int>(devices.size());
                devices.push_back({std::move(id), std::move(name)});
            }
            return true;
        };
        bool render = enumerate(eRender, p->output, p->outputNotify, p->devices, p->selected);
        bool capture = enumerate(eCapture, p->input, p->inputNotify, p->inputs, p->selectedInput);
        RefreshFormat();
        return render || capture;
    } catch (...) {
        return false;
    }
}

void Session::RefreshFormat() {
    if (!p)
        return;
    p->format = {};
    ComPtr<IMMDevice> dev;
    ComPtr<IPropertyStore> store;
    if (FAILED(p->enumerator->GetDefaultAudioEndpoint(eRender, eMultimedia, dev.GetAddressOf())) ||
        FAILED(dev->OpenPropertyStore(STGM_READ, store.GetAddressOf())))
        return;
    PROPVARIANT value;
    PropVariantInit(&value);
    if (SUCCEEDED(store->GetValue(deviceFormat, &value)) && value.vt == VT_BLOB)
        p->format = audio_display::parse(value.blob.pBlobData, value.blob.cbSize);
    PropVariantClear(&value);
}

audio_display::Format Session::Format() const {
    return p ? p->format : audio_display::Format{};
}

Values Session::Read() const {
    Values v;
    if (!p)
        return v;
    float f = 0;
    BOOL muted = FALSE;
    if (p->output && SUCCEEDED(p->output->GetMasterVolumeLevelScalar(&f)) &&
        SUCCEEDED(p->output->GetMute(&muted))) {
        v.volume = static_cast<int>(std::lround(f * 100));
        v.muted = muted != FALSE;
    }
    // "Muted" only when no active microphone can be heard.
    if (p->input)
        try {
            v.mic = predator::all_microphones_muted() ? 0 : 1;
        } catch (...) {}
    return v;
}

const std::vector<Device> &Session::Devices() const {
    static const std::vector<Device> empty;
    return p ? p->devices : empty;
}

int Session::Selected() const {
    return p ? p->selected : -1;
}
}
