#include "system/calibration/calibration_confirm.hpp"
#include "controls/panel/brightness_model.hpp"
#include "cpu/cpu_presets.hpp"
#include "cooling/temperature_history.hpp"
#include "hotkeys/hotkeys_model.hpp"
#include <GDIProfileGeometry.hpp>
namespace predator_icons = gdi_engine::predator_geometry;
#include <initializer_list>
#include <vector>
#include <GDIColorModel.hpp>
#include "cpu/cpu_power_model.hpp"
#include "system/settings/settings_model.hpp"
#include "cooling/cooling_model.hpp"
#include "predator/power/battery.hpp"
#include "predator/power/sensors.hpp"
#include <cmath>
#include <stdexcept>
#include <iostream>
using namespace predator;
using namespace predator::settings;

void check_at(bool ok, int line) {
    if (!ok)
        throw std::runtime_error("settings test failed at " + std::to_string(line));
}

#define check(...) check_at((__VA_ARGS__), __LINE__)

template <class F> void reject(F f) {
    try {
        f();
    } catch (const std::exception &) {
        return;
    }
    throw std::runtime_error("invalid setting accepted");
}

struct MockCanvas {
    struct Point {
        int x, y;
    };

    std::vector<int> trace;

    void point(int x, int y) {
        check(x >= 0 && x <= 48 && y >= 0 && y <= 48);
        trace.push_back(x);
        trace.push_back(y);
    }

    void line(int x, int y, int a, int b) {
        trace.push_back(1);
        point(x, y);
        point(a, b);
    }

    void path(std::initializer_list<Point> p) {
        check(p.size() > 1);
        trace.push_back(2);
        trace.push_back(static_cast<int>(p.size()));
        for (auto q : p)
            point(q.x, q.y);
    }

    void curve(int x, int y, std::initializer_list<Point> p) {
        check(p.size() > 0 && p.size() % 3 == 0);
        trace.push_back(3);
        point(x, y);
        trace.push_back(static_cast<int>(p.size()));
        for (auto q : p)
            point(q.x, q.y);
    }

    void circle(int x, int y, int r) {
        check(r > 0);
        trace.push_back(4);
        point(x, y);
        trace.push_back(r);
    }

    void solid(std::initializer_list<Point> p) {
        trace.push_back(6);
        for (auto q : p)
            point(q.x, q.y);
    }

    void slash() {
        trace.push_back(7);
        line(4, 4, 44, 44);
    }

    void rounded(int l, int t, int r, int b, int rad) {
        check(l < r && t < b && rad > 0);
        trace.push_back(5);
        point(l, t);
        point(r, b);
        trace.push_back(rad);
    }
};

int main() {
    check(control_ids::unique());
    check(control_ids::hardware_info != control_ids::prefs_reset);
    {
        controls_panel::BrightnessModel b;
        b.observed(12);
        check(!b.submit(12));
        check(!b.submit(101));
        check(b.submit(13));
        check(b.take() == 13);
        check(!b.submit(13)); // ENDTRACK while writing
        check(b.submit(14));
        check(b.submit(15));
        check(!b.submit(15));
        check(b.pending == 15);
        check(!b.accept_event(13, false, false, 100));
        check(b.take() == 15);
        check(!b.take());
        check(!b.accept_event(13, true, false, 100));
        check(!b.accept_event(13, false, true, 100));
        b.completed(100);
        check(!b.accept_event(13, false, false, 349));
        check(b.accept_event(15, false, false, 350));
        check(!b.submit(15));
        check(!b.accept_event(101, false, false, 500));
        b.observed(30);
        check(!b.submit(30));
        check(b.submit(29));
        check(b.take() == 29);
        check(b.submit(30));
        check(b.take() == 30); // returning to a previous level is a new request
    }

    std::array<MockCanvas, 13> icons;
    for (int i = 0; i < 13; ++i) {
        auto &c = icons[i];
        predator_icons::osd(c, i);
        check(!c.trace.empty());
        if (i < 5) {
            MockCanvas p;
            predator_icons::profile(p, 4 - i);
            check(p.trace == c.trace);
        }
    }
    for (unsigned i = 0; i < icons.size(); ++i)
        for (unsigned j = 0; j < i; ++j)
            check(icons[i].trace != icons[j].trace);
    check(layout::anchored_edge(0, 1920, 520) == 1388);
    check(layout::anchored_edge(0, 1040, 600) == 428);
    check(layout::anchored_edge(-1920, 0, 520) == -532);
    check(layout::anchored_edge(0, 530, 520) == 10);
    check(layout::anchored_edge(0, 400, 520) == 0);
    check(layout::width == 618);
    check(layout::prefs_body_end(true) == 3 * 30 + 2 * layout::vertical_gap);
    // Actual captured function flags and status; no command generation in simulation.
    check(battery_calibration_status({3, {1, 0, 0, 0, 0}}) == CalibrationStatus::Inactive);
    check(battery_calibration_status({3, {1, 1, 0, 0, 0}}) == CalibrationStatus::Active);
    check(battery_calibration_status({1, {1, 0, 0, 0, 0}}) == CalibrationStatus::Unsupported);
    check(battery_calibration_status({3, {1, 255, 0, 0, 0}}) == CalibrationStatus::Unknown);
    check(calibration_start_allowed({3, {0, 0, 0, 0, 0}}, true, 50));
    check(calibration_start_allowed({3, {1, 0, 0, 0, 0}}, true, 90));
    check(!calibration_start_allowed({3, {0, 1, 0, 0, 0}}, true, 90));
    check(calibration_start_allowed({3, {0, 0, 0, 0, 0}}, false, 90));
    check(calibration_start_allowed({3, {0, 0, 0, 0, 0}}, true, 49));
    check(calibration_start_allowed({3, {0, 0, 0, 0, 0}}, true, 255));
    check(!calibration_start_allowed({1, {0, 0, 0, 0, 0}}, true, 90));
    check(!calibration_start_allowed({3, {0, 255, 0, 0, 0}}, true, 90));
    check(calibration_cancel_allowed({3, {0, 1, 0, 0, 0}}));
    check(!calibration_cancel_allowed({3, {0, 0, 0, 0, 0}}));
    check(layout::calibration_buttons_y + 28 + layout::margin == layout::expanded_panel_height);

    // Color picker model: exact 8-bit RGB round trip, input and spectrum edges.
    namespace cp = gdi_engine::color_model;
    for (unsigned r = 0; r <= 255; r += 17)
        for (unsigned g = 0; g <= 255; g += 17)
            for (unsigned b = 0; b <= 255; b += 17) {
                const auto c = cp::unpack((r << 16) | (g << 8) | b);
                check(cp::pixel(cp::rgb(cp::hsv(c))) == cp::pixel(c));
            }
    check(cp::pixel(cp::rgb({360, 1, 1})) == 0xff0000);
    check(cp::pixel(cp::rgb({-120, 1, 1})) == 0x0000ff);
    check(cp::hsv({128, 128, 128}, 217).h == 217);
    check(cp::hsv({0, 0, 0}, 90).h == 90);
    check(cp::hex(L"#8000ff") && cp::pixel(*cp::hex(L"#8000ff")) == 0x8000ff);
    check(cp::hex(L"000000") && cp::hex(L"FFFFFF"));
    check(!cp::hex(L"12345") && !cp::hex(L"XYZXYZ") && !cp::hex(L"##000000"));
    check(cp::component(L"0") == 0 && cp::component(L"255") == 255 && !cp::component(L"256") &&
          !cp::component(L"-1") && !cp::component(L""));
    check(cp::spectrum_pixel({255, 0, 0}, 0, 0, 320, 180) == 0xffffff);
    check(cp::spectrum_pixel({255, 0, 0}, 319, 0, 320, 180) == 0xff0000);
    check(cp::spectrum_pixel({255, 0, 0}, 319, 179, 320, 180) == 0);
    using predator::Profile;
    // The displayed references are exact measured CA limits, not actual power draw.
    const unsigned pl1[] = {130, 105, 80, 55, 45}, pl2[] = {160, 160, 160, 160, 50};
    const double gpu_min[] = {140, 130, 106.49, 93.61, 90}, gpu_max[] = {140, 130, 107.81, 97.73, 90};
    for (unsigned i = 0; i < 5; ++i) {
        auto t = hotkeys_model::power_card(static_cast<Profile>(i), PowerSource::AC);
        check(t.pl1 == pl1[i] && t.pl2 == pl2[i] && t.gpu_min == gpu_min[i] && t.gpu_max == gpu_max[i]);
    }
    check(!hotkeys_model::power_card(static_cast<Profile>(255), PowerSource::AC).pl1);
    // Exhaustive source decoding; only corroborated AC grants unrestricted profiles.
    for (unsigned h = 0; h <= 255; ++h)
        for (unsigned w = 0; w <= 255; ++w) {
            auto source = confirmed_power_source(static_cast<uint8_t>(h), static_cast<uint8_t>(w));
            std::optional<PowerSource> expected;
            if (w == 0 && (h == 0 || h == 1 || h == 4))
                expected = PowerSource::Battery;
            else if (w == 1 && h == 1)
                expected = PowerSource::AC;
            else if (w == 1 && (h == 0 || h == 4))
                expected = PowerSource::UsbPd;
            check(source == expected);
            if (!source)
                continue;
            auto card = hotkeys_model::power_card(Profile::Balanced, *source);
            check(card.gpu_min.has_value() == (*source == PowerSource::AC));
            check(card.pl1.has_value());
        }
    check(hotkeys_model::decode("profiles=31\n").eco_threshold == 60);
    check(hotkeys_model::decode(hotkeys_model::encode({31, 73})).eco_threshold == 73);
    reject([&] { hotkeys_model::decode("profiles=31\neco_threshold=101\n"); });
    // Hotkeys backups reuse the exact parser of the resident configuration.
    {
        hotkeys_model::Preferences hp{7};
        auto data = hotkeys_model::encode(hp);
        auto parsed = hotkeys_model::decode(data);
        check(parsed.profiles == hp.profiles);
        check(hotkeys_model::encode(parsed) == data);
        reject([&] { hotkeys_model::decode(data + "tray=1\n"); });
        reject([&] { hotkeys_model::decode("profiles=0\n"); });
        reject([&] { hotkeys_model::decode("profiles=32\n"); });
        reject([&] { hotkeys_model::decode("version=1\n"); });
        reject([&] { hotkeys_model::decode(std::string(513, 'x')); });
    }
    check(hotkeys_model::layout::card_height == 96 && hotkeys_model::layout::card_extra == 33);
    auto battery_eco = hotkeys_model::power_card(Profile::Eco, PowerSource::Battery);
    check(battery_eco.pl1 == 55 && battery_eco.pl2 == 50 && !battery_eco.gpu_min);
    for (auto p : {Profile::Turbo, Profile::Performance, Profile::Quiet}) {
        auto card = hotkeys_model::power_card(p, PowerSource::Battery);
        check(!card.pl1 && !card.gpu_min);
    }
    for (unsigned i = 0; i < 5; ++i) {
        auto p = static_cast<Profile>(i);
        auto card = hotkeys_model::power_card(p, PowerSource::UsbPd),
             bat = hotkeys_model::power_card(p, PowerSource::Battery);
        check(card.pl1 == bat.pl1 && card.pl2 == bat.pl2 && !card.gpu_min);
    }
    for (unsigned i = 0; i <= 100; ++i)
        check(cpu_power_model::percent_text(std::to_wstring(i)) == i);
    for (auto s : {L"", L"-1", L"101", L"999", L" 1", L"1a", L"1.5", L"1234"})
        check(!cpu_power_model::percent_text(s));
    check(cpu_power_model::percent_text(L"025") == 25);
    {
        using namespace cpu_presets;
        std::array<Values, 2> custom{presets[3], reference};
        check(match_profile(presets[3], 7, &reference, custom) == 7);
        check(match_profile(presets[3], 0, &reference, custom) == 3);
        auto other = reference;
        other[4] = 77;
        check(match_profile(other, 1, &reference, custom) == current_plan);
        check(!find_issue(reference));
        other[1] = 90;
        other[5] = 80;
        const auto broken = find_issue(other);
        check(broken && broken->low == 1 && broken->high == 5 && !valid(other));
    }
    std::array<unsigned, 26> before{}, desired{};
    before[4] = 10;
    desired[0] = 20;
    auto order = cpu_power_model::order(before, desired);
    check(order[0] == 4 && order[1] == 0);
    std::array<bool, 26> seen{};
    for (auto i : order) {
        check(i < 26 && !seen[i]);
        seen[i] = true;
    }
    for (unsigned mask = 1; mask <= 31; ++mask) {
        for (unsigned i = 0; i < 5; ++i) {
            auto before = static_cast<Profile>(i);
            auto got = predator::next_available_profile(before, PowerSource::AC, mask);
            auto c = predator::next_ac_profile(before);
            std::optional<Profile> expected;
            for (int n = 0; n < 4; ++n) {
                if (mask & predator::profile_bit(*c)) {
                    expected = c;
                    break;
                }
                c = predator::next_ac_profile(*c);
            }
            check(got == expected);
            if (got)
                check(*got != before);
        }
    }
    check(!predator::next_available_profile(Profile::Eco, PowerSource::AC, 0));
    check(!predator::next_available_profile(Profile::Eco, PowerSource::AC, 32));
    check(predator::next_available_profile(Profile::Balanced, PowerSource::AC, 1) == Profile::Turbo);
    check(!predator::next_available_profile(Profile::Balanced, PowerSource::UsbPd, 1));
    hotkeys_model::Preferences hot;
    check(hotkeys_model::valid(hot));
    hot.profiles = 0;
    check(!hotkeys_model::valid(hot));

    using cooling::Mode;
    check(cooling::mode(0x41) == Mode::Auto);
    check(cooling::mode(0x82) == Mode::Maximum);
    check(cooling::mode(0xc3) == Mode::Manual);
    check(cooling::mode(0x43) == Mode::Manual);
    check(cooling::mode(0xc1) == Mode::Manual);
    check(cooling::recognized(0x43));
    check(cooling::recognized(0xc1));
    check(cooling::recognized(0x42));
    check(cooling::recognized(0x81));
    check(!cooling::recognized(0xff));
    check(cooling::valid({Mode::Manual, 50, 100}));
    check(cooling::valid({Mode::Manual, 49, 100}));
    check(cooling::valid({Mode::Manual, 0, 0}));
    check(!cooling::valid({Mode::Manual, 50, 101}));
    check(cooling::valid({Mode::Auto}));
    check(cooling::valid({Mode::Maximum}));
    check(cooling::valid({Mode::Manual, 75, 90, 0}));
    check(!cooling::valid({Mode::Manual, 75, 90, 2}));
    check(!cooling::valid({Mode::Auto, 75, 90, 0}));
    check(cooling::manual_mask(0x41) == 0);
    check(cooling::manual_mask(fan_manual_expected(ManualFan::Cpu)) == 1);
    check(cooling::manual_mask(fan_manual_expected(ManualFan::Gpu)) == 2);
    check(cooling::manual_mask(fan_manual_expected(ManualFan::Both)) == 3);
    check(cooling::valid({Mode::Manual, 0, 10, 0, 1, 0x43}));
    check(!cooling::valid({Mode::Manual, 0, 10, 1, 1, 0x43}));
    check(cooling::valid({Mode::Manual, 10, 0, 1, 2, 0xc1}));
    check(!cooling::valid({Mode::Manual, 10, 0, 1, 2, 0xc3}));
    check(cooling::valid({Mode::Manual, 0, 0, -1, 2, 0xc3}));
    check(cooling::valid({Mode::Auto, 0, 0, -1, 0, 0x43}));
    check(!cooling::valid({Mode::Manual, 0, 0, -1, 0, 0x43}));
    check(!cooling::valid({Mode::Manual, 0, 0, -1, 4, 0x43}));
    for (unsigned mask = 0; mask < 32; ++mask)
        check(cooling::monitor(mask & 1, mask & 2, mask & 4, mask & 8, mask & 16) == (mask == 1));
    check(cooling::thermal_exit_confirmed(false, 0));
    check(!cooling::thermal_exit_confirmed(true, 0));
    check(!cooling::thermal_exit_confirmed(false, 3));
    std::atomic<bool> sample{false};
    check(sensor_read_allowed());
    check(!sensor_read_allowed(&sample));
    sample.store(true);
    check(sensor_read_allowed(&sample));
    sample.store(false);
    check(!sensor_read_allowed(&sample));
    check(cooling_interval_ms() == 1000);
    Sensors cached{};
    auto channel = SensorChannel::CpuTemperature;
    for (unsigned i = 0; i < 5; ++i) {
        check(static_cast<unsigned>(channel) == i);
        update_sensor(cached, channel, static_cast<uint16_t>(i + 10));
        channel = next_sensor(channel);
    }
    check(channel == SensorChannel::CpuTemperature);
    check(cached.cpu_c == 10 && cached.cpu_rpm == 11 && cached.gpu_c == 12 && cached.gpu_rpm == 13 &&
          cached.auxiliary_c == 14);
    update_sensor(cached, SensorChannel::GpuTemperature, std::nullopt);
    check(!cached.gpu_c && cached.cpu_c == 10 && cached.cpu_rpm == 11 && cached.gpu_rpm == 13 &&
          cached.auxiliary_c == 14);
    BatteryRefresh refresh;
    check(!refresh.take(true, true, false, false));
    refresh.request(false);
    check(!refresh.take(true, true, false, false));
    refresh.request(true);
    refresh.request(true);
    check(!refresh.take(true, false, false, false));
    check(!refresh.take(true, true, true, false));
    check(refresh.take(true, true, false, false));
    check(!refresh.take(true, true, false, false));
    refresh.request(true);
    check(!refresh.take(false, true, false, false));
    check(!refresh.take(true, true, false, false));
    refresh.request(true);
    check(!refresh.take(true, true, false, true));
    check(!refresh.take(true, true, false, false));
    refresh.request(true);
    refresh.cancel();
    check(!refresh.take(true, true, false, false));
    refresh.request(true);
    check(refresh.take(true, true, false, false));
    check(post_animation_command(false) == 0x0006);
    check(post_animation_command(true) == 0x0106);
    check(!decode_post_animation(0));
    check(decode_post_animation(0x100));
    for (auto raw : {2ULL, 0x101ULL, 0x200ULL, 0xff00ULL, 0x10000ULL})
        reject([raw] { decode_post_animation(raw); });
    check(!valid(Field::PostAnimation, 2));
    // Every RGB effect layout uses one model for coordinates and height.
    temperature_history::History history;
    history.add(0, 100, 46);
    history.add(0, 100, 47);
    check(history.channels[0].size() == 1 && history.channels[0].at(0).value == 47);
    history.gap(200);
    check(history.channels[0].at(1).value == 0);
    history.add(0, 150, 49);
    check(history.channels[0].size() == 2);
    for (unsigned i = 0; i < 4000; ++i)
        history.add(0, 300 + i, 50);
    check(history.channels[0].size() == temperature_history::capacity);
    check(history.channels[0].at(history.channels[0].size() - 1).tick == 4299);
    check(history.channels[1].size() == 0);
    check(sizeof(temperature_history::History) < 64 * 1024);
    history.add(1, 100, 40);
    history.add(1, 100 + (1ULL << 32), 41);
    check(history.channels[1].size() == 1 && history.channels[1].at(0).value == 41);
    check(history.channels[0].first_at_or_after(4299) == history.channels[0].size() - 1);
    check(history.channels[0].first_at_or_after(4300) == history.channels[0].size());
    check(history.channels[0].first_at_or_after(0) == 0);
    check(predator::cooling::dismiss_on_blur(false, false) &&
          predator::cooling::dismiss_on_blur(false, true) &&
          !predator::cooling::dismiss_on_blur(true, false) && predator::cooling::dismiss_on_blur(true, true));
    check(history.range == 300 && !history.close_on_blur && !history.menu_open);
    check(temperature_history::ranges == std::array<unsigned, 8>{30, 60, 120, 300, 600, 900, 1800, 3600});
    auto direct = layout::rgb_layout(false, false, true), dynamic = layout::rgb_layout(true, false, false),
         breathing = layout::rgb_layout(true, false, true), wave = layout::rgb_layout(true, true, false);
    check(direct.height == direct.color + 25 + layout::margin);
    check(dynamic.height == direct.height);
    check(breathing.height == direct.height);
    check(dynamic.preview_height > breathing.preview_height);
    check(direct.preview_height > breathing.preview_height);
    check(layout::thermal_graph_top(false) + layout::thermal_graph_height(false) ==
          layout::thermal_graph_top(true) + layout::thermal_graph_height(true));
    check(layout::thermal_graph_height(false) - layout::thermal_graph_height(true) ==
          layout::thermal_options_height);
    check(layout::thermal_graph_height(true) > 200);
    check(wave.height == direct.height);
    check(wave.preview + wave.preview_height == wave.height - layout::margin);
    check(breathing.preview + breathing.preview_height + 6 == breathing.picker);
    check(direct.brightness == direct.effect && breathing.brightness == direct.brightness);
    check(wave.direction == wave.speed && direct.effect_label == direct.brightness_label);
    check(layout::content == 586 && layout::half == 289);
    for (bool speed : {false, true})
        for (bool direction : {false, true})
            for (bool colored : {false, true}) {
                auto a = layout::rgb_layout(speed, direction, colored);
                check(a.height == direct.height);
                check(a.preview_height >= layout::rgb_preview_height);
                if (colored)
                    check(a.preview + a.preview_height + 6 == a.picker);
                else
                    check(a.preview + a.preview_height == a.height - layout::margin);
            }
    check(layout::cooling_height ==
          layout::thermal_mode_height + layout::thermal_base_height + layout::thermal_status_height);
    {
        calibration_confirm::Sequence seq;
        check(!seq.release());
        for (unsigned i = 0; i < 10; ++i) {
            seq.press();
            seq.press();
            check(seq.release());
            check(!seq.release());
            check(seq.complete() == (i == 9));
        }
        seq.cancel();
        check(!seq.complete() && !seq.release());
    }
    {
        auto a = cpu_presets::reference, b = a;
        unsigned n = 0;
        for (unsigned i = 0; i < 26; ++i)
            if (cpu_presets::dynamic(i)) {
                b[i] = (a[i] + 1) % 101;
                ++n;
            }
        check(n == 6 && cpu_presets::matches(a, b));
        check(cpu_presets::serialize_owned(a) == cpu_presets::serialize_owned(b));
        check(cpu_presets::matches(a, cpu_presets::parse_owned(cpu_presets::serialize_owned(b))));
        b[0] = 9;
        check(!cpu_presets::matches(a, b));
    }
    check(layout::vertical_gap == 6);
    check(layout::rgb_actions_y + layout::rgb_actions_height + layout::vertical_gap == layout::devices_y);
    check(layout::devices_y + 34 + layout::vertical_gap == direct.effect_label);
    check(direct.effect_label + 18 + layout::vertical_gap == direct.effect);
    check(direct.picker + 26 + layout::vertical_gap == direct.color);
    check(layout::prefs_top(false) == layout::battery_header_y);
    check(layout::battery_header_y == layout::windows_lock_y + 24 + layout::vertical_gap);
    for (bool battery : {false, true})
        for (bool prefs : {false, true}) {
            check(layout::prefs_top(battery) == layout::battery_header_y);
            check(layout::system_panel_height(battery, prefs) ==
                  layout::panel_height(battery) + (battery ? 0 : layout::preferences_extra_height(prefs)));
        }
    check(layout::system_panel_height(false, false) == layout::battery_header_y + 30 + layout::margin);
    check(layout::system_panel_height(false, true) - layout::system_panel_height(false, false) ==
          2 * (30 + layout::vertical_gap));
    check(direct.divider > direct.brightness + 28 && direct.color > direct.picker + 26);
    check(wave.direction > wave.brightness + 28);
    check(layout::panel_top - layout::navigation_top - layout::navigation_height == layout::vertical_gap);
    check(layout::mux_y == 0 && layout::usb_y == 0);
    check(layout::rgb_actions_y == layout::panel_top);
    check(layout::thermal_mode_height == 30 + layout::vertical_gap);
    check(layout::thermal_graph_top(false) == 28 + layout::vertical_gap);
    check(layout::graph_extent(600, 100) == 494);
    check(layout::graph_extent(800, 100) == 694);
    check(layout::graph_extent(40, 100) == 1);
    check(layout::system_extra(false, false) == layout::preferences_extra_height(false));
    check(layout::system_extra(false, true) - layout::system_extra(false, false) == 76);
    check(layout::system_height(false) == layout::panel_top + layout::panel_height(false));
    check(layout::system_height(true) == layout::panel_top + layout::panel_height(true));
    check(layout::viewport_height(805, 600) == 600);
    check(layout::viewport_height(400, 600) == 400);
    check(layout::scroll_limit(674, 469) == 205);
    check(layout::clamp_scroll(999, 674, 469) == 205);
    check(layout::clamp_scroll(-1, 674, 469) == 0);
    check(layout::clamp_scroll(50, 400, 600) == 0);
    check(layout::battery_limit_y >=
          layout::mux_y + layout::combo_offset + layout::combo_closed_height + layout::vertical_gap);
    check(layout::battery_limit_y == layout::overdrive_y);
    check(layout::overdrive_y + 24 + layout::vertical_gap == layout::timer_y);
    check(layout::timer_y == layout::post_y);
    check(layout::post_y + 24 + layout::vertical_gap == layout::windows_lock_y);
    check(layout::windows_lock_y + 30 <= layout::battery_header_y);
    check(layout::battery_header_y + layout::battery_header_height < layout::telemetry_top);
    check(layout::panel_height(true) >= layout::telemetry_top +
                                            (layout::telemetry_count / 2 - 1) * layout::telemetry_step +
                                            layout::telemetry_height);

    check(layout::telemetry_count == 14 && layout::calibration_index == 13);
    check(layout::calibration_note_y >=
          layout::telemetry_top + (layout::telemetry_count / 2) * layout::telemetry_step);
    check(battery_capacity(0, true) == 0);
    check(!battery_capacity(123, false));
    check(!battery_capacity(0xffffffffu, true));
    check(!battery_voltage(0));
    check(!battery_voltage(0xffffffffu));
    check(battery_voltage(16420) == 16420);
    check(!battery_rate((std::numeric_limits<int32_t>::min)(), true));
    check(!battery_rate(100, false));
    check(battery_rate(0, true) == 0);
    BatteryTelemetry b;
    b.voltage_mv = 16000;
    b.rate_mw = -24000;
    b.full_mwh = 90000;
    b.remaining_mwh = 45000;
    check(battery_current_a(b) == -1.5);
    check(battery_charge_percent(b) == 50.0);
    b.remaining_mwh = 91000;
    check(!battery_charge_percent(b));
    b.voltage_mv.reset();
    check(!battery_current_a(b));

    check(battery_cycle_count(16) == 16);
    check(!battery_cycle_count(0));
    check(!battery_cycle_count(0xffffffffu));
    check(!battery_temperature_c(0));
    check(!battery_temperature_c(0xffffffffu));
    check(!battery_temperature_c(1000));
    check(std::abs(*battery_temperature_c(2982) - 25.05) < 0.001);
    auto acer_temp = acer_battery_temperature_c(true, 2963);
    check(acer_temp.has_value());
    check(std::abs(*acer_temp - 23.15) < 0.001);
    auto dcom_temp = acer_battery_temperature_c(std::nullopt, 2964);
    check(dcom_temp.has_value());
    check(std::abs(*dcom_temp - 23.25) < 0.001);
    check(!acer_battery_temperature_c(std::nullopt, 0));
    check(!acer_battery_temperature_c(std::nullopt, 0xffffffffULL));
    check(!acer_battery_temperature_c(std::nullopt, 0x100000b94ULL));
    check(!acer_battery_temperature_c(false, 2963));
    check(!acer_battery_temperature_c(true, 0));
    check(!acer_battery_temperature_c(true, 0xffffffffULL));
    check(!acer_battery_temperature_c(true, 0x100000b93ULL));
    for (int i = 0; i < 3; ++i) {
        auto m = mux_mode(i);
        check(mux_index(m) == i);
        check(mux_command(m) == static_cast<unsigned>((i + 1) * 256 + 2));
    }
    for (int i = 0; i < 4; ++i) {
        auto u = usb_mode(i);
        check(usb_index(u) == i);
        check(usb_index(decode_usb(usb_command(u) & ~255ULL)) == i);
    }
    check(!usb_mode(0).enabled && usb_mode(0).cutoff == 0);
    check(usb_index({false, 10}) == 0);
    check(usb_index({false, 20}) == 0);
    reject([] { mux_mode(-1); });
    reject([] { mux_mode(3); });
    reject([] { usb_mode(4); });
    reject([] { usb_index({true, 0}); });
    for (auto f : {Field::Mux, Field::Battery, Field::Usb, Field::Overdrive, Field::PostAnimation}) {
        check(can_apply(f, 0, 1, false, true));
        check(!can_apply(f, 0, 0, false, true));
        check(!can_apply(f, std::nullopt, 1, false, true));
        check(!can_apply(f, 0, 1, true, true));
        check(!can_apply(f, 0, 1, false, false));
        check(!can_apply(f, 0, -1, false, true));
        check(!can_apply(f, 99, 1, false, true));
    }
    check(!valid(Field::Battery, 2));
    check(!valid(Field::Overdrive, 2));
    check(!valid(Field::Mux, 3));
    check(!valid(Field::Usb, 4));
    std::cout << "OK\n";
}
