#pragma once
// Only instantiated while the user opens the floating Devices panel.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include "ui/dark_ui.hpp"
#include "controls/devices/core/device_core.hpp"
#include "controls/connectivity/audio/audio.hpp"
#include <GDIPopup.hpp>
#include "../popup_fit.hpp"
#include <GDINativeHost.hpp>
#include <setupapi.h>
#include <devpropdef.h>
#include <cfgmgr32.h>
#include <bluetoothapis.h>
#include <atomic>
#include <set>
#include <vector>
#include <map>
#include <algorithm>
#include <cwctype>
#include <cstring>
#include <utility>

namespace devices_panel {
using Item = devices_core::DeviceRecord;

struct Category {
    const wchar_t *title;
    gdi_engine::Glyph icon;
    std::vector<Item> items;
    devices_core::Category type;
};

enum RefreshMask : unsigned {
    RefreshNone = 0,
    RefreshPnp = 1u << 0,
    RefreshBluetooth = 1u << 1,
    RefreshDisplay = 1u << 2,
    RefreshAudio = 1u << 3,
    RefreshNetwork = 1u << 4,
    RefreshStorage = 1u << 5,
    RefreshAll = (1u << 6) - 1
};

bool begins(const std::wstring &s, const wchar_t *p);

std::wstring upper(std::wstring s);

std::wstring property(HDEVINFO list, SP_DEVINFO_DATA &dev, DWORD key);

std::wstring device_property(HDEVINFO list, SP_DEVINFO_DATA &dev, const DEVPROPKEY &key);

std::wstring device_hardware_id(HDEVINFO list, SP_DEVINFO_DATA &dev);

std::wstring device_container_id(HDEVINFO list, SP_DEVINFO_DATA &dev);

std::wstring device_location(HDEVINFO list, SP_DEVINFO_DATA &dev);

std::wstring regstr(HKEY key, const wchar_t *name);

bool com_name(const std::wstring &name);

std::wstring driver_version(HDEVINFO list, SP_DEVINFO_DATA &dev);

std::vector<std::pair<std::wstring, std::wstring>> expanded_metadata(const Item &item);

// Filas de la ficha desplegada (estado y conexión ya van bajo el nombre).
std::vector<std::pair<std::wstring, std::wstring>> card_metadata(const Item &item);
bool copyable(const std::wstring &label);
inline constexpr int group_h = 40, item_h = 42, line_h = 22, card_extra = 14;

struct PnpList {
    HDEVINFO h = INVALID_HANDLE_VALUE;

    ~PnpList();
};

void pnp(std::vector<Category> &groups);

void bluetooth(Category &group);

void displays(Category &group);

void storage(Category &group);


void network(Category &group);

struct Panel {
    Audio::Session &audio;
    HFONT font{};
    HWND window{}, anchor{};
    unsigned dpi = 96;
    RECT area{};
    gdi_engine::ScrollBar bar;
    std::vector<HWND> lines;
    std::vector<int> tops;
    HCMNOTIFICATION notification{}, interfaces{};
    HANDLE network_notification{}, address_notification{};
    std::atomic<bool> pending{false};
    std::atomic<unsigned> dirty{RefreshAll};
    std::atomic<HWND> receiver{nullptr};
    static constexpr UINT changed = WM_APP + 194;
    static constexpr UINT_PTR refresh_timer = 0xD154;
    devices_core::Registry registry;
    std::vector<Category> groups{{L"Puertos COM", gdi_engine::Glyph::Terminal, {}, devices_core::Category::Serial},
                                 {L"USB", gdi_engine::Glyph::Usb, {}, devices_core::Category::Usb},
                                 {L"Bluetooth", gdi_engine::Glyph::Bluetooth, {}, devices_core::Category::Bluetooth},
                                 {L"Pantallas", gdi_engine::Glyph::System, {}, devices_core::Category::Display},
                                 {L"Audio", gdi_engine::Glyph::Activity, {}, devices_core::Category::Audio},
                                 {L"Red", gdi_engine::Glyph::Ethernet, {}, devices_core::Category::Network},
                                 {L"Almacenamiento", gdi_engine::Glyph::Drive, {}, devices_core::Category::Storage},
                                 {L"USB4 / Thunderbolt", gdi_engine::Glyph::Usb, {}, devices_core::Category::Usb4},
                                 {L"Impresoras y escáneres", gdi_engine::Glyph::System, {}, devices_core::Category::PrinterScanner},
                                 {L"Cámaras y webcams", gdi_engine::Glyph::System, {}, devices_core::Category::Camera},
                                 {L"Teclados y ratones", gdi_engine::Glyph::Usb, {}, devices_core::Category::Hid}};
    struct Row {
        int group, item; // item < 0: título del grupo
    };

    std::vector<Row> rows; // Una ventana en lines por cada fila.
    int open_group = -1;   // Grupo desplegado; abre con todos plegados.
    std::wstring expanded_id; // Dispositivo desplegado, como mucho uno.
    int copied_line = -1;     // Línea de la ficha recién copiada.
    static constexpr int margin = 4;
    static constexpr int panel_width = 430;
    int row_height(size_t index) const;

    explicit Panel(Audio::Session &a, HFONT f);

    void layout();

    bool copy_at_cursor(size_t index);

    void draw(const DRAWITEMSTRUCT &d) const;

    void refresh(unsigned mask = RefreshAll);

    void notify(unsigned mask = RefreshAll) noexcept;

    static DWORD CALLBACK pnp_event(HCMNOTIFICATION, PVOID context, CM_NOTIFY_ACTION, PCM_NOTIFY_EVENT_DATA,
                                    DWORD);

    static void CALLBACK net_event(PVOID context, PMIB_IPINTERFACE_ROW, MIB_NOTIFICATION_TYPE);

    static void CALLBACK address_event(PVOID context, PMIB_UNICASTIPADDRESS_ROW, MIB_NOTIFICATION_TYPE);

    template <gdi_engine::Glyph G> static void glyph(HDC dc, RECT r, COLORREF ink, COLORREF paper) noexcept {
        gdi_engine::draw(dc, (r.left + r.right) / 2, (r.top + r.bottom) / 2, r.right - r.left, G, ink, paper);
    }

    template <gdi_engine::PredatorGlyph G>
    static void pred_glyph(HDC dc, RECT r, COLORREF ink, COLORREF paper) noexcept {
        gdi_engine::draw_predator(dc, (r.left + r.right) / 2, (r.top + r.bottom) / 2, r.right - r.left, G,
                                  ink, paper);
    }

    static bool init(HWND h, RECT r, unsigned dpi, void *p) noexcept;

    static void destroy(HWND, void *p) noexcept;

    static void paint(HDC dc, RECT r, unsigned dpi, const gdi_engine::Theme &t, void *p) noexcept;

    static bool message(HWND, UINT m, WPARAM, LPARAM, LRESULT &out, void *p) noexcept;
};

void show(HWND anchor, Audio::Session &audio, HFONT font);
}
