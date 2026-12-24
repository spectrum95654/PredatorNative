#include "controls/audio_display_model.hpp"
#include <array>
#include <iostream>
using namespace audio_display;

struct Row {
    std::wstring id, stable;
    int volume;
    bool stale = false;
};

int main() {
    std::array<unsigned char, 40> b{};
    auto u16 = [&](int i, unsigned v) {
        b[i] = v & 255;
        b[i + 1] = (v >> 8) & 255;
    };
    auto u32 = [&](int i, unsigned v) {
        u16(i, v & 65535);
        u16(i + 2, v >> 16);
    };
    u16(0, 1);
    u16(2, 2);
    u32(4, 48000);
    u32(8, 288000);
    u16(12, 6);
    u16(14, 24);
    auto f = parse(b.data(), 16);
    if (!f || f.pcm_bps() != 2304000 || label(f) != L"2 canales · 24 bits · 2304 kbps · 48 kHz")
        return 1;
    u16(14, 16);
    u16(12, 4);
    u32(4, 44100);
    if (label(parse(b.data(), 18)) != L"2 canales · 16 bits · 1411,2 kbps · 44,1 kHz")
        return 2;
    u16(0, 0xfffe);
    u16(14, 32);
    u16(12, 8);
    u16(16, 22);
    u16(18, 24);
    u32(4, 48000);
    u16(24, 1);
    b[30] = 0x10;
    b[32] = 0x80;
    b[35] = 0xaa;
    b[37] = 0x38;
    b[38] = 0x9b;
    b[39] = 0x71;
    if (parse(b.data(), 40).bits != 24 || parse(b.data(), 40).pcm_bps() != 2304000)
        return 3;
    if (parse(b.data(), 39) || parse(b.data(), 15) || parse(nullptr, 40))
        return 4;
    b[39] = 0;
    if (parse(b.data(), 40))
        return 5;
    b[39] = 0x71;
    u16(18, 33);
    if (parse(b.data(), 40))
        return 6;
    u16(18, 32);
    u16(24, 3);
    if (parse(b.data(), 40).pcm_bps() != 3072000)
        return 7;
    u16(2, 1);
    u16(12, 4);
    if (label(parse(b.data(), 40)) != L"1 canal · 32 bits · 1536 kbps · 48 kHz")
        return 8;
    std::vector<Row> prev{{L"A1", L"A", 85}, {L"B1", L"B", 40}};
    auto rows = reconcile(prev, std::vector<Row>{}, true);
    if (rows.size() != 2 || !rows[0].stale || rows[0].volume != 85)
        return 9;
    rows = reconcile(rows, std::vector<Row>{{L"B2", L"B", 42}}, true);
    if (rows.size() != 2 || !rows[0].stale || rows[1].stale || rows[1].id != L"B2" || rows[1].volume != 42)
        return 10;
    rows = reconcile(rows, std::vector<Row>{{L"B2", L"B", 43}, {L"A2", L"A", 70}, {L"C1", L"C", 10}}, true);
    if (rows.size() != 3 || rows[0].id != L"A2" || rows[0].volume != 70 || rows[0].stale ||
        rows[1].id != L"B2" || rows[2].id != L"C1")
        return 11;
    rows = reconcile(rows, std::vector<Row>{{L"B2", L"B", 43}}, false);
    if (rows.size() != 1 || rows[0].id != L"B2")
        return 12;
    prev = {{L"X1", L"X", 20}, {L"X2", L"X", 40}};
    rows = reconcile(prev, std::vector<Row>{{L"X2", L"X", 50}}, true);
    if (rows.size() != 2 || !rows[0].stale || rows[1].stale || rows[1].id != L"X2")
        return 13;
    std::cout << "Audio format and session reconciliation OK\n";
    return 0;
}
