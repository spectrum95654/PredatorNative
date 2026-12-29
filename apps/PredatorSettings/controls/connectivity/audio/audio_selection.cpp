#include "audio_internal.hpp"

namespace Audio {
HRESULT Session::Select(int i) {
    if (!p || i < 0 || static_cast<size_t>(i) >= p->devices.size())
        return E_INVALIDARG;
    ComPtr<PolicyConfig> policy;
    auto hr =
        CoCreateInstance(policyClass, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(policy.GetAddressOf()));
    if (FAILED(hr))
        return hr;
    auto id = p->devices[static_cast<size_t>(i)].id;
    hr = policy->SetDefaultEndpoint(id.c_str(), eMultimedia);
    if (SUCCEEDED(hr))
        hr = policy->SetDefaultEndpoint(id.c_str(), eConsole);
    return hr;
}

const std::vector<Device> &Session::Inputs() const {
    static const std::vector<Device> empty;
    return p ? p->inputs : empty;
}

int Session::SelectedInput() const {
    return p ? p->selectedInput : -1;
}

HRESULT Session::SelectInput(int i) {
    if (!p || i < 0 || static_cast<size_t>(i) >= p->inputs.size())
        return E_INVALIDARG;
    ComPtr<PolicyConfig> policy;
    auto hr =
        CoCreateInstance(policyClass, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(policy.GetAddressOf()));
    if (FAILED(hr))
        return hr;
    auto id = p->inputs[static_cast<size_t>(i)].id;
    hr = policy->SetDefaultEndpoint(id.c_str(), eMultimedia);
    if (SUCCEEDED(hr))
        hr = policy->SetDefaultEndpoint(id.c_str(), eConsole);
    if (SUCCEEDED(hr))
        hr = policy->SetDefaultEndpoint(id.c_str(), eCommunications);
    return hr;
}
}
