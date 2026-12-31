#include <cassert>
#include "preferences/preferences_model.hpp"
#include <iostream>
#include <stdexcept>
using namespace preferences_model;

void check(bool value) {
    if (!value)
        throw std::runtime_error("Unified preferences test failed");
}

template <class F> void reject(F f) {
    try {
        f();
    } catch (const std::exception &) {
        return;
    }
    throw std::runtime_error("Invalid unified settings accepted");
}

int main() {
    {
        // Modos: ida y vuelta, línea dañada y coincidencia con el estado del equipo.
        preferences_model::Settings m;
        m.modes[2] = {1, 1, 3, 2, 60};
        const auto back = preferences_model::decode(preferences_model::encode(m));
        assert(back.modes == m.modes);
        auto bad = modes_model::defaults;
        modes_model::decode_line(bad, "Mode1=9,0,0,0,0");
        modes_model::decode_line(bad, "Mode4=1,1,1,1,1");
        assert(bad == modes_model::defaults);
        modes_model::State state{2u, 1u, 4u, 2u};
        assert(modes_model::matches(modes_model::defaults[2], state));
        assert(!modes_model::matches(modes_model::defaults[0], state));
        assert(!modes_model::matches(modes_model::Mode{}, state));
    }
    Settings empty{};
    auto text = encode(empty);
    check(encode(decode(text)) == text);
    check(rgb::complete(decode(text).lighting));
    check(rgb::active_reports(decode(text).lighting).size() == 3);
    for (auto target : {rgb::LedTarget::Keyboard, rgb::LedTarget::Button, rgb::LedTarget::Lid}) {
        auto m = rgb::remembered(empty.lighting, target, rgb::LedEffect::Static);
        check(m.brightness == 50);
        for (unsigned i = 0; i < rgb::color_count(target, m.effect); ++i)
            check(rgb::same_color(m.colors[i], {255, 255, 255}));
    }
    Settings s{};
    s.lighting = rgb::default_preferences();
    s.lighting.muted = true;
    s.hotkeys = {5};
    auto encoded = encode(s);
    auto saved = decode(encoded);
    check(encode(saved) == encoded);
    check(saved.lighting.muted && rgb::complete(saved.lighting));
    check(saved.hotkeys.profiles == 5);
    auto legacy_hotkeys = encoded;
    auto threshold_line = legacy_hotkeys.find("eco_threshold=60\n");
    legacy_hotkeys.erase(threshold_line, 17);
    check(decode(legacy_hotkeys).hotkeys.eco_threshold == 60);
    auto custom = s;
    custom.hotkeys.eco_threshold = 73;
    check(decode(encode(custom)).hotkeys.eco_threshold == 73);
    auto edited = saved;
    edited.hotkeys.profiles = 2;
    check(rgb::encode(decode(encode(edited)).lighting) == rgb::encode(s.lighting));
    edited = saved;
    edited.lighting.muted = false;
    check(hotkeys_model::encode(decode(encode(edited)).hotkeys) == hotkeys_model::encode(s.hotkeys));
    auto crlf = encoded;
    for (size_t pos = 0; (pos = crlf.find('\n', pos)) != std::string::npos; pos += 2)
        crlf.insert(pos, 1, '\r');
    check(encode(decode(crlf)) == encoded);
    reject([&] { decode(""); });
    reject([&] { decode("rgb_version=2\n"); });
    reject([&] {
        auto bad = encoded;
        bad.replace(bad.find("SchemaVersion=2"), 15, "SchemaVersion=3");
        decode(bad);
    });
    check(encode(decode(encoded + "[Other]\nfoo=1\n")) == encoded);
    check(encode(decode(encoded + "[RGB]\n")) == encoded);
    auto bad = encoded;
    bad.replace(bad.find("profiles=5"), 10, "profiles=999");
    check(decode(bad).hotkeys.profiles == predator::all_profiles_mask && decode(bad).lighting.muted);
    auto migrated_text = encoded;
    migrated_text.replace(migrated_text.find("SchemaVersion=2"), 15, "SchemaVersion=1");
    migrated_text.insert(migrated_text.find("[RGB]\n") + 6, "rgb_version=3\n");
    check(encode(decode(migrated_text)) == encoded);
    check(decode(encoded + "[Unknown]\n" + std::string(20000, 'x')).lighting.muted);

    auto old = encoded.substr(0, encoded.find("[Thermal]"));
    check(encode(decode(old)) == encoded);
    auto therm = saved;
    therm.thermal.selected = 3;
    auto &profile = therm.thermal.slots[3];
    profile.name = "Frio";
    profile.seconds = 600;
    profile.quant = 5;
    profile.hysteresis = 3;
    thermal_model::move_point(profile.gpu, 2, 52, 99);
    auto t = decode(encode(therm));
    check(t.thermal.selected == 3 && t.thermal.slots[3].seconds == 600 && t.thermal.slots[3].name == "Frio" &&
          t.thermal.slots[3].gpu[2].v == 70 && t.thermal.slots[3].gpu[2].t == 52);
    check(thermal_model::interpolate(t.thermal.slots[3].gpu, 46) == 58);
    reject([&] {
        auto bad = therm;
        bad.thermal.slots[0].seconds = 0;
        encode(bad);
    });
    reject([&] {
        auto bad = therm;
        bad.thermal.slots[0].name = "a|b";
        encode(bad);
    });
    check(encode(decode(encoded + "Active=1\n")) == encoded);
    auto curve = thermal_model::default_curve();
    check(thermal_model::add_point(curve, 65, 78));
    check(!thermal_model::add_point(curve, 65, 78));
    check(thermal_model::remove_point(curve, 4));
    check(!thermal_model::remove_point(curve, 0));
    check(thermal_model::valid_curve(curve));
    auto table = thermal_model::compile(curve, 5);
    check(table[0] == 40 && table[70] == 100 && table[35] == 80);
    thermal_model::Control controller{table, 2};
    check(controller.sample(70) == 85);
    check(controller.sample(69) == 85);
    check(controller.sample(63) == 80);
    check(controller.sample(80) == 100);
    std::string legacy = "Selected=7\n";
    for (unsigned i = 1; i <= 8; ++i)
        legacy += "Slot" + std::to_string(i) + "=5|Perfil " + std::to_string(i) +
                  "|40,45,55,70,85,100|40,45,55,70,85,100\n";
    auto migrated = thermal_model::decode(legacy);
    check(migrated.selected == 0 && migrated.slots[0].name == "Silencioso" &&
          migrated.slots[0].seconds == 300 && migrated.slots[0].cpu.back().t == 100 &&
          !migrated.archived[3].empty());
    check(thermal_model::encode(thermal_model::decode(thermal_model::encode(migrated))) ==
          thermal_model::encode(migrated));
    check(encode(decode(encoded + "[Window]\nx=-1200\ny=42\n")) == encoded);
    check(encode(decode(encoded + "[Window]\nx=99999999999\ny=2\n")) == encoded);
    auto incomplete = s;
    incomplete.lighting = {};
    check(rgb::complete(decode(encode(incomplete)).lighting));
    for (auto v : cpu_presets::presets)
        check(cpu_presets::valid(v) && cpu_presets::parse(cpu_presets::serialize(v)) == v);
    auto cp = s;
    cp.cpu.selected = 8;
    cp.cpu.custom[0][4] = 77;
    cp.cpu.custom[1][4] = 88;
    auto cp_read = decode(encode(cp));
    check(cp_read.cpu.selected == 8 && cp_read.cpu.custom[0][4] == 77 && cp_read.cpu.custom[1][4] == 88);
    auto invalid = encode(cp);
    auto x = invalid.find("Custom1=");
    auto y = invalid.find('\n', x);
    invalid.replace(x, y - x, "Custom1=invalid");
    auto recovered = decode(invalid);
    check(recovered.cpu.custom[0] == cpu_presets::reference && recovered.cpu.custom[1][4] == 88 &&
          recovered.cpu.selected == 8);
    using predator::cooling::Mode;
    using predator::cooling::Request;
    auto cooling = s;
    cooling.cooling = {45, 40, 2};
    auto cool = decode(encode(cooling));
    check(cool.cooling == cooling.cooling);
    check(predator::cooling::remember(cool.cooling, Request{Mode::Auto, 100, 100, -1, 0, 0xc1}) ==
          cool.cooling);
    check(predator::cooling::remember(cool.cooling, Request{Mode::Maximum, 100, 100, -1, 0, 0xc1}) ==
          cool.cooling);
    auto next = predator::cooling::remember(cool.cooling, Request{Mode::Manual, 55, 60, 1, 2, 0xc1});
    check(next.cpu == 45 && next.gpu == 60 && next.mask == 2);
    auto legacy_cooling = encode(cooling);
    legacy_cooling.resize(legacy_cooling.find("[Cooling]"));
    check(decode(legacy_cooling).cooling == predator::cooling::Preferences{});
    auto broken = encode(cooling);
    broken.replace(broken.find("CpuSpeed=45"), 11, "CpuSpeed=999");
    auto fixed = decode(broken);
    check(fixed.cooling.cpu == 100 && fixed.cooling.gpu == 40 && fixed.cooling.mask == 2);
    check(!decode(encoded).cooling_close_on_blur);
    auto focus = empty;
    focus.cooling_close_on_blur = true;
    check(decode(encode(focus)).cooling_close_on_blur);
    check(!decode(encoded + "CloseOnBlur=9\n").cooling_close_on_blur);
    check(encode(cp).find("rgb_version") == std::string::npos);
    // El tema lo decide Windows: ya no se guarda, y los archivos antiguos siguen cargando.
    check(encoded.find("Dark=") == std::string::npos);
    auto old_theme = encoded;
    old_theme.insert(old_theme.find("[RGB]"), "Dark=1\n");
    check(encode(decode(old_theme)) == encode(decode(encoded)));
    check(encoded.find("BrightnessStep=") == std::string::npos);
    std::cout
        << "Unified settings: defaults, round trip, section preservation, non-destructive recovery, presets\n";
}
