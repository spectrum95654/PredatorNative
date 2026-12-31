#include "cooling/thermal/thermal_model.hpp"
#include <stdexcept>
#include <iostream>
using namespace thermal_model;

void check(bool value) {
    if (!value)
        throw std::runtime_error("Thermal safety policy failed");
}

// Deja solo los primeros `count` números de la cabecera del perfil, como en versiones anteriores.
static std::string keep_fields(const std::string &text, int count) {
    std::size_t at = 0;
    while (count--)
        at = text.find_first_of(",|", at + 1);
    return text.substr(0, at) + text.substr(text.find('|'));
}

int main() {
    check(safety_period_ms == 1000);
    check(!valid_temperature(0) && valid_temperature(1) && valid_temperature(65) && valid_temperature(75) &&
          valid_temperature(100) && valid_temperature(105));
    check(valid_channels(0) && !valid_channels(4) && valid_channels(1) && valid_channels(2) &&
          valid_channels(3));
    // Every switch combination, including missing telemetry and its return.
    for (unsigned mask = 0; mask < 4; ++mask) {
        check(available_channels(mask, 70, 80) == mask);
        check(available_channels(mask, 70, 0) == (mask & 1));
        check(available_channels(mask, 0, 80) == (mask & 2));
        check(available_channels(mask, 0, 0) == 0);
    }
    check(available_channels(3, 100, 105) == 3);
    check(!release_manual(0, 3) && !release_manual(1, 3) && !release_manual(2, 3) && !release_manual(3, 3));
    check(release_manual(3, 1) && release_manual(3, 2) && release_manual(1, 2) && release_manual(2, 1) &&
          release_manual(3, 0));
    Profile p;
    p.name = "Test";
    for (unsigned mask = 0; mask < 4; ++mask) {
        p.channels = mask;
        check(valid(p));
        check(decode_profile(encode_profile(p)).channels == mask);
    }
    p.channels = 3;
    auto old = encode_profile(p);
    old = keep_fields(old, 3); // formato sin canales
    check(decode_profile(old).channels == 3);
    p.channels = 4;
    check(!valid(p));
    Telemetry t{43, 47, 39, 30, 27};
    auto unpacked = unpack(pack(t));
    check(unpacked.cpu == 43 && unpacked.gpu == 47 && unpacked.system == 39 && unpacked.cpu_percent == 30 &&
          unpacked.gpu_percent == 27);
    auto missing = unpack(pack({}));
    check(!missing.cpu && !missing.gpu && !missing.system && missing.cpu_percent == 127 &&
          missing.gpu_percent == 127);
    check(!write_due(70, 70, true) && !write_due(70, 70, false));
    check(write_due(72, 70, false) && write_due(72, 70, true));
    check(!write_due(68, 70, false) && write_due(68, 70, true));
    Control c{compile(default_curve(), 2), 2};
    auto accepted = c.sample(60);
    check(accepted == 70);
    auto desired = c.sample(50);
    check(desired < accepted && !write_due(desired, accepted, false));
    c.last = accepted;
    check(c.sample(59) == accepted);
    check(c.sample(70) > accepted);
    { // Filtro de picos: un pico corto se ignora, el calor sostenido sube.
        Control k{compile(default_curve(), 2), 2};
        k.rise = 3;
        const auto base = k.sample(60);
        check(k.sample(75) == base && k.sample(75) == base && k.sample(60) == base);
        check(k.sample(75) == base && k.sample(75) == base && k.sample(75) == base);
        check(k.sample(75) > base);
        Control u{compile(default_curve(), 2), 2};
        u.rise = 30;
        const auto low = u.sample(60);
        check(u.sample(90) == low); // El filtro también rige en alta temperatura.
    }
    { // Perfiles anteriores sin el campo del filtro.
        Profile q;
        q.name = "a";
        q.hysteresis = 10;
        q.rise = 30;
        const auto text = encode_profile(q);
        check(decode_profile(text).rise == 30 && decode_profile(text).hysteresis == 10);
        auto before = text;
        before = keep_fields(before, 4); // formato sin filtro
        check(decode_profile(before).rise == 3);
        q.rise = 4;
        check(!valid(q));
    }
    { // Rampa: sube y baja por pasos; 0 salta directo.
        check(ramp(30, 90, 10, 2) == 40 && ramp(85, 90, 10, 2) == 90 && ramp(30, 90, 0, 2) == 90);
        check(ramp(90, 30, 10, 2) == 88 && ramp(31, 30, 10, 2) == 30 && ramp(90, 30, 10, 0) == 30);
    }
    { // Perfiles sin los campos de rampa.
        Profile q;
        q.name = "a";
        q.ramp_up = 0;
        q.ramp_down = 7;
        const auto text = encode_profile(q);
        check(decode_profile(text).ramp_up == 0 && decode_profile(text).ramp_down == 7);
        auto before = text;
        before.erase(before.find(",0,7|"), 4);
        check(decode_profile(before).rise == q.rise && decode_profile(before).ramp_up == 10 &&
              decode_profile(before).ramp_down == 2);
        q.ramp_up = 11;
        check(!valid(q));
    }
    std::cout
        << "Thermal safety: full temperature range, invalid samples, changed-only writes and filtered rises\n";
}
