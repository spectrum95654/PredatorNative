#pragma once
#include "audio.hpp"
#include "predator/devices/audio.hpp"
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <propsys.h>
#include <propvarutil.h>
#include <wrl/client.h>
#include <atomic>
#include <cmath>
#include <new>
#include <mmreg.h>
using Microsoft::WRL::ComPtr;

namespace Audio {
namespace detail {
// Private Windows policy interface. Only the SetDefaultEndpoint slot is invoked.
// The documented MMDevice and EndpointVolume APIs handle enumeration and volume.
struct __declspec(uuid("f8679f50-850a-41cf-9c72-430f290290c8")) PolicyConfig : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Slot0() = 0;
    virtual HRESULT STDMETHODCALLTYPE Slot1() = 0;
    virtual HRESULT STDMETHODCALLTYPE Slot2() = 0;
    virtual HRESULT STDMETHODCALLTYPE Slot3() = 0;
    virtual HRESULT STDMETHODCALLTYPE Slot4() = 0;
    virtual HRESULT STDMETHODCALLTYPE Slot5() = 0;
    virtual HRESULT STDMETHODCALLTYPE Slot6() = 0;
    virtual HRESULT STDMETHODCALLTYPE Slot7() = 0;
    virtual HRESULT STDMETHODCALLTYPE Slot8() = 0;
    virtual HRESULT STDMETHODCALLTYPE Slot9() = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDefaultEndpoint(PCWSTR, ERole) = 0;
    virtual HRESULT STDMETHODCALLTYPE Slot11() = 0;
};

inline constexpr PROPERTYKEY friendlyName = {
    {0xa45c254e, 0xdf1c, 0x4efd, {0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}}, 14};
inline constexpr PROPERTYKEY deviceFormat = {
    {0xf19f064d, 0x082c, 0x4e27, {0xbc, 0x73, 0x68, 0x82, 0xa1, 0xbb, 0x8e, 0x4c}},
    0}; // PKEY_AudioEngine_DeviceFormat
inline constexpr GUID policyClass = {0x870af99c, 0x171d, 0x4f9e, {0xaf, 0x0d, 0xe6, 0x3d, 0xf4, 0x0c, 0x2b, 0xc9}};

class Callback final : public IAudioEndpointVolumeCallback, public IMMNotificationClient {
    std::atomic<ULONG> refs{1};
    HWND target;
    UINT message;
    WPARAM serial;

    HRESULT Send(LPARAM kind) noexcept;

public:
    Callback(HWND h, UINT m, WPARAM s);

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override;

    ULONG STDMETHODCALLTYPE AddRef() override;

    ULONG STDMETHODCALLTYPE Release() override;

    HRESULT STDMETHODCALLTYPE OnNotify(PAUDIO_VOLUME_NOTIFICATION_DATA) override;

    HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR, DWORD) override;

    HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR) override;

    HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR) override;

    HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow, ERole, LPCWSTR) override;

    HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY key) override;
};

std::wstring Id(IMMDevice *dev);

std::wstring Name(IMMDevice *dev);
}
using namespace detail;

struct Session::Impl {
    ComPtr<IMMDeviceEnumerator> enumerator;
    ComPtr<IAudioEndpointVolume> output, input;
    Callback *callback = nullptr;
    bool deviceNotify = false, outputNotify = false, inputNotify = false, com = false;
    audio_display::Format format{};
    std::vector<Device> devices, inputs;
    int selected = -1, selectedInput = -1;

    void Unbind();

    ~Impl();

    bool Bind(EDataFlow flow, ComPtr<IAudioEndpointVolume> &target, bool &notify,
              std::wstring *id = nullptr);
};
}
