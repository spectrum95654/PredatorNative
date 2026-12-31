#pragma once
#include <GDIControls.hpp>

// Un icono por efecto, en el orden de rgb::effects.
inline constexpr gdi_engine::Glyph effect_icons[] = {
    gdi_engine::Glyph::Edit,      gdi_engine::Glyph::Rectangle, gdi_engine::Glyph::Wind,
    gdi_engine::Glyph::Palette,   gdi_engine::Glyph::Activity,  gdi_engine::Glyph::NextTrack,
    gdi_engine::Glyph::Maximize,  gdi_engine::Glyph::LiftOff,   gdi_engine::Glyph::Rain};
