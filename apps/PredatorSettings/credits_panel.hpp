#pragma once
#include "predator_version.hpp"
#include <GDIComposite.hpp>
#ifdef PREDATOR_NEXUS_SHARED
#include <nexus/ui/about.hpp>
#endif
#include <GDIPredator.hpp>

namespace credits_panel {
inline void emblem(HDC dc, RECT r, COLORREF ink, COLORREF paper) noexcept {
    gdi_engine::fill(dc, r, paper);
    gdi_engine::draw_predator(dc, (r.left + r.right) / 2, (r.top + r.bottom) / 2,
                              (std::min)(r.right - r.left, r.bottom - r.top),
                              gdi_engine::PredatorGlyph::ExtraEmblem, ink, paper);
}

inline void show(HWND anchor) {
    using Line = gdi_engine::AboutLine;
    const Line lines[] = {{L"Control integral. Eficiencia nativa.", 14, Line::Tone::Accent},
                          {L"Desarrollado por Abel Elias Ledo Amachi"},
                          {L"C++ nativo · Win32 · x64 · GDIEngine"},
                          {L"a.ledo.amachi@gmail.com"},
                          {L"Proyecto independiente, no afiliado a Acer.", 11, Line::Tone::Muted}};
    gdi_engine::AboutConfig c;
    c.title = L"PredatorNative v" PREDATOR_VERSION_W L" x64";
    c.lines = lines;
    c.count = 5;
    c.width = 373;
    c.emblem = emblem;
#ifdef PREDATOR_NEXUS_SHARED
    nexus::ui::show_about(anchor,c);
#else
    gdi_engine::show_about_popup(anchor, c);
#endif
}
}
