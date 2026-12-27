#include "audio_internal.hpp"

namespace Audio {
namespace detail {

std::wstring Id(IMMDevice *dev) {
    LPWSTR value = nullptr;
    std::wstring out;
    if (SUCCEEDED(dev->GetId(&value)) && value) {
        try {
            out = value;
        } catch (...) {
            CoTaskMemFree(value);
            throw;
        }
    }
    CoTaskMemFree(value);
    return out;
}

std::wstring Name(IMMDevice *dev) {
    ComPtr<IPropertyStore> store;
    PROPVARIANT value;
    PropVariantInit(&value);
    std::wstring out;
    if (SUCCEEDED(dev->OpenPropertyStore(STGM_READ, store.GetAddressOf())) &&
        SUCCEEDED(store->GetValue(friendlyName, &value)) && value.vt == VT_LPWSTR && value.pwszVal) {
        try {
            out = value.pwszVal;
        } catch (...) {
            PropVariantClear(&value);
            throw;
        }
    }
    PropVariantClear(&value);
    return out;
}
}
}
