#include "audio/audio_visual_model.hpp"
#include <iostream>

struct Row {
    std::wstring id, stable;
    int volume;
    bool stale = false;
};

int main() {
    using gdi_engine::no_list_row;
    gdi_engine::ListReconciliation p;
    std::vector<Row> old{{L"A1", L"A", 85}, {L"B1", L"B", 40}, {L"C1", L"C", 60}};
    std::vector<Row> now{{L"C1", L"C", 61}, {L"B2", L"B", 42}, {L"D1", L"D", 20}};
    if (!audio_visual::plan(old, now, 1, 2, p) || p.incoming != std::vector<std::size_t>{1, 0, 2} ||
        p.previous != std::vector<std::size_t>{1, 2, no_list_row} || p.anchor != 0 || p.focus != 1 ||
        now[p.incoming[0]].volume != 42)
        return 1;
    if (!audio_visual::plan(old, now, 0, 0, p) || p.anchor != 0 || p.focus != no_list_row)
        return 2;
    old = {{L"X1", L"X", 20}, {L"X2", L"X", 40}};
    now = {{L"X2", L"X", 50}, {L"X3", L"X", 80}};
    if (!audio_visual::plan(old, now, 1, 1, p) || p.incoming != std::vector<std::size_t>{1, 0} ||
        p.focus != 1 || p.anchor != 1)
        return 3;
    if (!audio_visual::plan(old, std::vector<Row>{}, 0, 0, p) || !p.incoming.empty() ||
        p.focus != no_list_row || p.anchor != no_list_row)
        return 4;
    now = {{L"X2", L"X", 50}, {L"X2", L"X", 80}};
    if (audio_visual::plan(old, now, 0, 0, p))
        return 5;
    std::cout << "GDIEngine visual identity integration OK\n";
    return 0;
}
