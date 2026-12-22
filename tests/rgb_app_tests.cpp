#include "restore_plan.hpp"
#include "rgb_preferences.hpp"
#include "rgb_queue.hpp"
#include <stdexcept>
#include <iostream>
using namespace rgb;

void check(bool b) {
    if (!b)
        throw std::runtime_error("RGB app test failed");
}

int main() {
    {
        auto p = rgb::default_preferences();
        auto plan = rgb::restore_plan(p);
        check(plan.pending == 15 && plan.keyboard == 50u);
        plan.a4_done(1);
        plan.a4_done(2);
        check(plan.pending == 9);
        plan.a0_done(true);
        check(plan.pending == 1 && plan.needs_a0());
        plan.a4_done(0);
        check(plan.pending == 8);
        plan.a0_done(true);
        check(plan.pending == 0);
        p.muted = true;
        auto off = rgb::restore_plan(p);
        check(off.targets[0].empty() && off.keyboard == 0u && off.pending == 14);
        check(!off.targets[1].empty() && !off.targets[2].empty());
    }
    for (auto target : {LedTarget::Keyboard, LedTarget::Button, LedTarget::Lid})
        for (bool brightness_only : {false, true}) {
            auto route = rgb::brightness_route(target, brightness_only);
            check(route.a0 == (target == LedTarget::Keyboard));
            check(route.a4 == (target != LedTarget::Keyboard || !brightness_only));
        }
    for (unsigned i = 0; i <= 100; ++i) {
        check(native_keyboard_brightness(keyboard_brightness(i)));
        check(native_keyboard_brightness(i) == (i % 25 == 0));
    }

    // Unknown/in-flight hardware state must never show or toggle a switch.
    check(!timer_switch_value({}, false) && !timer_switch_request({}, false));
    check(!timer_switch_value(0, true) && !timer_switch_value(30, true));
    check(timer_switch_value(0, false) == false && timer_switch_value(30, false) == true);
    check(timer_switch_request(0, false) == 30u && timer_switch_request(30, false) == 0u);
    check(timer_switch_request(0, true) == 0u && timer_switch_request(30, true) == 30u);
    check(!timer_switch_value(15, false) && !timer_switch_request(15, false));

    // v0.5.9: stale timer, multiple edits, edits arriving during a worker, and close.
    EditQueue queue;
    check(!queue.pending() && queue.take(0) == 0);
    check(!queue.mark(3, 0));
    check(queue.mark(0, 100));
    check(queue.remaining(100) == 300);
    check(queue.mark(1, 250));
    check(queue.take(400) == 0 && queue.remaining(400) == 150);
    check(queue.take(550) == 3 && !queue.pending());
    check(queue.mark(2, 600));
    check(queue.mark(2, 650));
    check(queue.take(949) == 0);
    check(queue.take(950) == 4);
    check(queue.take(950) == 0);
    check(queue.mark(1, 1000));
    check(queue.take(1001, true) == 2 && !queue.pending());
    const std::uint64_t long_uptime = 0x100000000ULL;
    check(queue.mark(0, long_uptime));
    check(queue.take(long_uptime + 299) == 0);
    check(queue.take(long_uptime + 300) == 1);
    for (auto v : {L"", L"A", L"AABB", L"00000", L"0000000", L"#112233", L"00000G", L" 00000"})
        check(!parse_hex_color(v));
    auto black_color = parse_hex_color(L"000000");
    auto mixed = parse_hex_color(L"aB09fF");
    check(black_color && same_color(*black_color, {0, 0, 0}));
    check(mixed && same_color(*mixed, {0xab, 9, 255}));
    check(!same_color(*mixed, *black_color));

    check(parse_slider_value(L"0", 0, 100) == 0u);
    check(parse_slider_value(L"100", 0, 100) == 100u);
    check(parse_slider_value(L"041", 0, 100) == 41u);
    for (auto v : {L"", L"-1", L"101", L"1000", L"1.5", L"a", L" 5"})
        check(!parse_slider_value(v, 0, 100));
    for (auto target : {LedTarget::Keyboard, LedTarget::Button, LedTarget::Lid}) {
        auto hi = speed_max(target);
        check(parse_slider_value(L"1", 1, hi) == 1u);
        check(parse_slider_value(std::to_wstring(hi), 1, hi) == hi);
        check(!parse_slider_value(L"0", 1, hi));
        check(!parse_slider_value(std::to_wstring(hi + 1), 1, hi));
    }
    // Captures: Direct uses individual masks, uniform Static a global report; multicolor Static is experimental.
    Preferences p;
    auto direct = default_mode(LedTarget::Keyboard, LedEffect::Direct);
    direct.brightness = 100;
    direct.colors = {LedColor{255, 0, 0}, LedColor{255, 255, 0}, LedColor{0, 255, 0}, LedColor{0, 0, 255}};
    auto batch = reports(LedTarget::Keyboard, direct);
    check(batch.size() == 4);
    for (unsigned i = 0; i < 4; ++i) {
        auto r = led_effect(batch[i]);
        check(r[2] == 2 && r[3] == 100 && r[5] == 0 && r[9] == (1u << i));
        check(r[6] == direct.colors[i].r && r[7] == direct.colors[i].g && r[8] == direct.colors[i].b);
    }
    remember(p, LedTarget::Keyboard, direct, true);
    auto stat = default_mode(LedTarget::Keyboard, LedEffect::Static);
    for (auto &color : stat.colors)
        color = {255, 0, 255};
    check(led_effect(reports(LedTarget::Keyboard, stat).front()) ==
          LedReport{0xa4, 0x21, 2, 50, 0, 2, 255, 0, 255, 15, 0});
    remember(p, LedTarget::Keyboard, stat, true);
    check(active_reports(p).size() == 1);
    check(same_target(p, LedTarget::Keyboard, stat));
    check(!same_target(p, LedTarget::Keyboard, direct));
    // Four distinct static colors are independent from Direct and use byte 5 = 02.
    auto multi = stat;
    multi.colors = {LedColor{255, 0, 0}, LedColor{0, 255, 0}, LedColor{0, 0, 255}, LedColor{255, 255, 0}};
    check(color_count(LedTarget::Keyboard, LedEffect::Static) == 4);
    auto mb = reports(LedTarget::Keyboard, multi);
    check(mb.size() == 4);
    for (unsigned i = 0; i < 4; ++i) {
        auto r = led_effect(mb[i]);
        check(r == LedReport{0xa4, 0x21, 2, 50, 0, 2, multi.colors[i].r, multi.colors[i].g, multi.colors[i].b,
                             static_cast<uint8_t>(1u << i), 0});
    }
    auto experimental = p;
    remember(experimental, LedTarget::Keyboard, multi, true);
    check(!same_target(experimental, LedTarget::Keyboard, stat));
    auto roundtrip = decode(encode(experimental));
    check(same_target(roundtrip, LedTarget::Keyboard, multi));
    check(same_color(remembered(roundtrip, LedTarget::Keyboard, LedEffect::Direct).colors[3],
                     direct.colors[3]));
    auto black = multi;
    for (auto &color : black.colors)
        color = {0, 0, 0};
    remember(experimental, LedTarget::Keyboard, black, true);
    check(same_target(decode(encode(experimental)), LedTarget::Keyboard, black));
    auto button = default_mode(LedTarget::Button, LedEffect::Breathing);
    button.brightness = 50;
    button.colors[0] = {0, 0, 255};
    check(led_effect(reports(LedTarget::Button, button).front()) ==
          LedReport{0xa4, 0x65, 4, 50, 3, 0, 0, 0, 255, 0, 0});
    remember(p, LedTarget::Button, button, true);
    auto lid = default_mode(LedTarget::Lid, LedEffect::Breathing);
    lid.colors[0] = {0, 255, 255};
    check(color_count(LedTarget::Lid, lid.effect) == 0);
    check(led_effect(reports(LedTarget::Lid, lid).front()) ==
          LedReport{0xa4, 0x83, 4, 50, 3, 0, 0, 0, 0, 0, 0});
    remember(p, LedTarget::Lid, lid, true);
    check(active_reports(p).size() == 3);
    auto encoded = encode(p);
    auto loaded = decode(encoded);
    check(encode(loaded) == encoded);
    check(remembered(loaded, LedTarget::Keyboard, LedEffect::Direct).brightness == 100);
    check(same_color(remembered(loaded, LedTarget::Keyboard, LedEffect::Direct).colors[3], {0, 0, 255}));
    remember(loaded, LedTarget::Keyboard, direct, true);
    check(active_reports(loaded).size() == 6);
    check(same_color(remembered(loaded, LedTarget::Keyboard, LedEffect::Static).colors[0], {255, 0, 255}));
    check(same_target(loaded, LedTarget::Button, button));
    // All advertised UI combinations; no OPMODE and no color on dynamic multicolor modes.
    for (auto t : {LedTarget::Keyboard, LedTarget::Button, LedTarget::Lid})
        for (size_t j = 0; j < (t == LedTarget::Keyboard ? effects.size() : 4u); ++j) {
            auto m = default_mode(t, effects[j]);
            check(mode_index(m.effect) == j);
            for (auto l : reports(t, m))
                check(led_effect(l)[2] != 6);
        }
    auto reject = [](auto f) {
        try {
            f();
        } catch (const std::exception &) {
            return;
        }
        throw std::runtime_error("invalid RGB accepted");
    };
    reject([&] {
        auto m = direct;
        m.effect = LedEffect::OperatingMode;
        remember(p, LedTarget::Keyboard, m, true);
    });
    reject([&] {
        auto m = direct;
        m.brightness = 101;
        remember(p, LedTarget::Keyboard, m, true);
    });
    reject([&] {
        auto m = default_mode(LedTarget::Keyboard, LedEffect::Wave);
        remember(p, LedTarget::Lid, m, true);
    });
    for (auto s : {"rgb_version=2\n", "rgb_version=2\nactive=0,12\n", "rgb_version=4\n",
                   "rgb_version=2\nactive=3,2\n", "rgb_version=2\nactive=0,256\n"})
        reject([&] { decode(s); });
    reject([&] { decode(encoded + "active=0,2\n"); });
    // General off must preserve all active/inactive modes, with only three black static reports.
    check(complete(p));
    check(!complete(Preferences{}));
    auto muted = p;
    muted.muted = true;
    auto off = active_reports(muted);
    check(off.size() == 3);
    for (size_t i = 0; i < off.size(); ++i) {
        const auto &r = off[i];
        check(r.target == target_at(i) && r.brightness == 0 && r.effect == LedEffect::Static &&
              same_color(r.color, {0, 0, 0}));
    }
    // Logon and resume use the same full RGB preferences, including partial configurations.
    auto restored = active_reports(loaded);
    check(restored.size() == 6);
    check(restored[0].target == LedTarget::Keyboard);
    check(led_effect(restored[4]) == led_effect(reports(LedTarget::Button, button).front()));
    check(led_effect(restored[5]) == led_effect(reports(LedTarget::Lid, lid).front()));
    Preferences partial;
    remember(partial, LedTarget::Keyboard, direct, true);
    check(active_reports(partial).size() == 4);
    remember(partial, LedTarget::Lid, lid, true);
    auto some = active_reports(partial);
    check(some.size() == 5 && some.back().target == LedTarget::Lid);
    auto mute_text = encode(muted);
    check(mute_text.find("muted=1\n") != std::string::npos);
    auto reloaded = decode(mute_text);
    check(reloaded.muted);
    reloaded.muted = false;
    check(encode(reloaded) == encoded);
    check(!decode(encoded).muted);
    check(!decode(encoded + "muted=0\n").muted);
    reject([&] { decode("rgb_version=2\nmuted=1\n"); });
    reject([&] { decode(mute_text + "muted=0\n"); });
    reject([&] { decode(encoded + "muted=2\n"); });
    auto defaults = default_preferences();
    check(complete(defaults) && !defaults.muted && active_reports(defaults).size() == 3);
    check(remembered(defaults, LedTarget::Button, LedEffect::Static).brightness == 50);
    check(remembered(defaults, LedTarget::Keyboard, LedEffect::Static).brightness == 50);
    // No preference means no writes. Persistence only after real changes; empty preferences never restored.
    check(active_reports(Preferences{}).empty());
    check(!preferences_changed(p, p));
    check(preferences_changed(p, loaded));
    check(preferences_changed(p, muted));
    std::cout << "RGB v3: captured reports, independent mode memory, validation, change detection\n";
}
