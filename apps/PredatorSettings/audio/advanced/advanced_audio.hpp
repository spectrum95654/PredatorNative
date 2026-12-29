#pragma once
// MTA session lifetime is scoped to the popup. The UI never uses a COM session
// pointer; callbacks post changes to the worker, which publishes immutable values.
#include <GDINativeHost.hpp>
#include <GDIComposite.hpp>
#include <GDIResources.hpp>
#include <GDIShellIcon.hpp>
#include "audio/audio_visual_model.hpp"
#include "audio/spatial/spatial_audio.hpp"
#include "audio/audio_display_model.hpp"
#include <GDIDialog.hpp>
#include <GDIPopup.hpp>
#include <GDIScrollBar.hpp>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <audiopolicy.h>
#include <wrl/client.h>
#include <atomic>
#include <mutex>
#include <thread>
#include <memory>
#include <map>
#include <vector>
#include <cmath>
#include <algorithm>
#include <array>
#include <stdexcept>
#include <utility>
#include <cwchar>

namespace advanced_audio {
using Microsoft::WRL::ComPtr;

struct Value {
    std::wstring id, name, path, stable;
    int volume = -1;
    bool muted = false, stale = false;
};

struct Snapshot {
    std::vector<Value> sessions;
    int microphone = -1;
    bool error = false;
    spatial_audio::View spatial;
    unsigned spatial_completed = 0;
    std::wstring spatial_error, visual_endpoint;
};

struct Command {
    std::wstring id;
    int value;
    bool mute = false;
    unsigned spatial_request = 0;
    spatial_audio::GuidBytes target{};
}; // empty id = input endpoint volume

inline constexpr UINT update_message = WM_APP + 195;

struct Signal {
    HANDLE stop = CreateEventW(nullptr, TRUE, FALSE, nullptr),
           wake = CreateEventW(nullptr, FALSE, FALSE, nullptr),
           ready = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    std::mutex mutex;
    std::vector<Command> commands;
    std::vector<ComPtr<IAudioSessionControl>> incoming;
    Snapshot current;
    std::atomic<bool> rebind{false}, session_rebind{false}, posted{false}, spatial_dirty{true};
    std::atomic<unsigned> epoch{0};
    std::atomic<HWND> receiver{nullptr};

    ~Signal();

    bool valid() const noexcept;

    void notify() noexcept;

    void publish(Snapshot s);

    Snapshot snapshot();

    void command(Command c);
};

class Callback final : public IAudioSessionNotification,
                       public IAudioSessionEvents,
                       public IAudioEndpointVolumeCallback,
                       public IMMNotificationClient {
    std::atomic<ULONG> refs{1};
    std::shared_ptr<Signal> sig;
    unsigned epoch = 0;

    bool current() const noexcept;

    HRESULT changed() noexcept;

    HRESULT device() noexcept;

public:
    explicit Callback(std::shared_ptr<Signal> s, unsigned e = 0);

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **p) override;

    ULONG STDMETHODCALLTYPE AddRef() override;

    ULONG STDMETHODCALLTYPE Release() override;

    HRESULT STDMETHODCALLTYPE OnSessionCreated(IAudioSessionControl *s) override;

    HRESULT STDMETHODCALLTYPE OnDisplayNameChanged(LPCWSTR, LPCGUID) override;

    HRESULT STDMETHODCALLTYPE OnIconPathChanged(LPCWSTR, LPCGUID) override;

    HRESULT STDMETHODCALLTYPE OnSimpleVolumeChanged(float, BOOL, LPCGUID) override;

    HRESULT STDMETHODCALLTYPE OnChannelVolumeChanged(DWORD, float[], DWORD, LPCGUID) override;

    HRESULT STDMETHODCALLTYPE OnGroupingParamChanged(LPCGUID, LPCGUID) override;

    HRESULT STDMETHODCALLTYPE OnStateChanged(AudioSessionState) override;

    HRESULT STDMETHODCALLTYPE OnSessionDisconnected(AudioSessionDisconnectReason reason) override;

    HRESULT STDMETHODCALLTYPE OnNotify(PAUDIO_VOLUME_NOTIFICATION_DATA) override;

    HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR, DWORD) override;

    HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR) override;

    HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR) override;

    HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow, ERole, LPCWSTR) override;

    HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY) override;
};

std::wstring string_take(LPWSTR p);

std::wstring process_path(DWORD pid);

int percent(float f) noexcept;

struct Entry {
    ComPtr<IAudioSessionControl2> control;
    ComPtr<ISimpleAudioVolume> volume;
    bool registered = false;
    std::wstring path, stable;
};

class Worker {
    std::shared_ptr<Signal> sig_;
    std::thread thread_;

    struct Context {
        std::shared_ptr<Signal> sig;
        ComPtr<IMMDeviceEnumerator> enumerator;
        ComPtr<IAudioSessionManager2> manager;
        ComPtr<IAudioEndpointVolume> input;
        ComPtr<Callback> cb, session_cb;
        std::map<std::wstring, Entry> entries;
        spatial_audio::Controller spatial;
        spatial_audio::View spatial_view;
        unsigned spatial_completed = 0;
        std::wstring render_endpoint, spatial_error;
        std::vector<Value> displayed;
        ULONGLONG recover_until = 0;
        bool device_notify = false, session_notify = false, input_notify = false;

        explicit Context(std::shared_ptr<Signal> s);

        void clear_endpoints();

        ~Context();

        void add(IAudioSessionControl *control);

        void bind(bool recover = false);

        void prune_sessions();

        void enumerate_sessions();

        void apply(const Command &c);

        void publish();

        void run();
    };

    static void run(std::shared_ptr<Signal> s) noexcept;

public:
    Worker();

    ~Worker();

    Worker(const Worker &) = delete;
    Worker &operator=(const Worker &) = delete;

    void attach(HWND h);

    void detach();

    Snapshot snapshot();

    void command(Command c);

    // A bounded initial wait solely to size the popup; all further updates use events.
    void initial();
};

struct Popup {
    Worker worker;
    HFONT font{};
    HWND window{}, mic{}, spatial{};
    RECT bounds{};
    unsigned dpi = 96;
    Snapshot data;
    int slots = 0, first = 0;
    gdi_engine::ScrollBar scroll;
    bool refreshing = false;
    unsigned spatial_request = 0, pending = 0;
    std::vector<std::wstring> spatial_labels;

    struct Row {
        HWND slider{}, mute{};
        std::wstring id, path, name;
        gdi_engine::ShellIcon icon;
        int shown_mute = -1, shown_volume = -2;
        bool visible = false;
    };

    std::array<Row, 6> rows{};

    explicit Popup(HFONT f);

    int px(int v) const;

    void set_position(HWND c, int value, bool writable = true);

    gdi_engine::SliderRowLayout row_layout(int i) const noexcept;

    void invalidate_row(int i);

    void invalidate_mic();

    void refresh_spatial();

    void refresh();

    void show_rows();

    static bool init(HWND h, RECT r, unsigned dpi, void *p) noexcept;

    static void destroy(HWND, void *p) noexcept;

    static void paint(HDC dc, RECT r, unsigned dpi, const gdi_engine::Theme &t, void *p) noexcept;

    static bool message(HWND h, UINT m, WPARAM w, LPARAM l, LRESULT &result, void *p) noexcept;
};

void show(HWND anchor, HFONT font);
}
