#pragma once
// Only instantiated while the user opens the floating Devices panel.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include "ui/dark_ui.hpp"
#include "Audio.h"
#include <GDIPopup.hpp>
#include <GDIGrid.hpp>
#include <setupapi.h>
#include <cfgmgr32.h>
#include <bluetoothapis.h>
#include <atomic>
#include <set>
#include <vector>
#include <map>
#include <algorithm>
#include <cwctype>
#include <cstring>

namespace devices_panel {
struct Item {
    std::wstring key, title, detail, port, manufacturer, driver, instance;
};

struct Category {
    const wchar_t *title;
    gdi_engine::Glyph icon;
    std::vector<Item> items;
};

bool begins(const std::wstring &s, const wchar_t *p);

std::wstring upper(std::wstring s);

std::wstring property(HDEVINFO list, SP_DEVINFO_DATA &dev, DWORD key);

std::wstring regstr(HKEY key, const wchar_t *name);

bool com_name(const std::wstring &name);

std::wstring driver_version(HDEVINFO list, SP_DEVINFO_DATA &dev);

struct PnpList {
    HDEVINFO h = INVALID_HANDLE_VALUE;

    ~PnpList();
};

void pnp(std::vector<Category> &groups);

void bluetooth(Category &group);

void displays(Category &group);

void storage(Category &group);

std::wstring rate_text(ULONG64 speed);

void network(Category &group, std::wstring &net_name, std::wstring &net_ip, std::wstring &net_rx,
                    std::wstring &net_tx);

struct Panel {
    Audio::Session &audio;
    HFONT font{};
    HWND grid{}, window{};
    HCMNOTIFICATION notification{}, interfaces{};
    HANDLE network_notification{}, address_notification{};
    std::wstring net_name = L"Sin conexión de red", net_ip = L"—", net_rx = L"—", net_tx = L"—";
    std::atomic<bool> pending{false};
    std::atomic<HWND> receiver{nullptr};
    static constexpr UINT changed = WM_APP + 194;
    std::vector<Category> groups{{L"Puertos COM", gdi_engine::Glyph::Terminal, {}},
                                 {L"USB", gdi_engine::Glyph::Usb, {}},
                                 {L"Bluetooth", gdi_engine::Glyph::Bluetooth, {}},
                                 {L"Pantallas", gdi_engine::Glyph::System, {}},
                                 {L"Audio", gdi_engine::Glyph::Activity, {}},
                                 {L"Red", gdi_engine::Glyph::Ethernet, {}},
                                 {L"Almacenamiento", gdi_engine::Glyph::Drive, {}},
                                 {L"USB4 / Thunderbolt", gdi_engine::Glyph::Usb, {}}};
    std::set<std::wstring, std::less<>> expanded{L"Puertos COM"};

    struct Row {
        int group, item, detail;
    };

    std::vector<Row> rows;

    explicit Panel(Audio::Session &a, HFONT f);

    void rebuild();

    void refresh();

    void notify() noexcept;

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

    static gdi_engine::GridCellVisual visual(void *p, int row, int col) noexcept;

    static void text(void *p, int row, int col, wchar_t *buf, int capacity) noexcept;

    static gdi_engine::GridTreeNode tree(void *p, int row) noexcept;

    static int toggle(void *p, int row) noexcept;

    const Item *selected() const;

    static bool init(HWND h, RECT r, unsigned dpi, void *p) noexcept;

    static void destroy(HWND, void *p) noexcept;

    static void paint(HDC dc, RECT r, unsigned dpi, const gdi_engine::Theme &t, void *p) noexcept;

    static bool message(HWND, UINT m, WPARAM, LPARAM, LRESULT &out, void *p) noexcept;
};

void show(HWND anchor, Audio::Session &audio, HFONT font);
}
