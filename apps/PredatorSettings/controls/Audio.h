#pragma once
#include "Platform.h"
#include <memory>
#include <string>
#include <vector>
namespace Audio {
struct Device {std::wstring id,name;};
struct Values {int volume=-1;bool muted=false;int mic=-1;};
class Session {
    struct Impl; std::unique_ptr<Impl> p;
public:
    Session();~Session();Session(const Session&)=delete;Session& operator=(const Session&)=delete;
    bool Open(HWND receiver,UINT message,WPARAM serial);
    void Close();bool RefreshDevices();Values Read() const;
    const std::vector<Device>& Devices() const;int Selected() const;const std::vector<Device>& Inputs() const;int SelectedInput() const;HRESULT SelectInput(int index);
    HRESULT Volume(int value);HRESULT Mute(bool value);HRESULT Mic(bool enabled);HRESULT Select(int index);
};
}
