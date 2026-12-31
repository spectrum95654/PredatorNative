#include "thermal_model.hpp"

namespace thermal_model {

Curve default_curve() {
    return {{30, 40}, {40, 45}, {50, 55}, {60, 70}, {70, 85}, {80, 100}, {100, 100}};
}

Settings::Settings() {
    for (unsigned i = 0; i < slots.size(); ++i)
        slots[i].name = names[i];
}

bool valid_name(std::string_view s) {
    return !s.empty() && s.size() <= 128 &&
           std::none_of(s.begin(), s.end(), [](unsigned char c) { return c < 32 || c == 127 || c == '|'; });
}

bool valid_curve(const Curve &c) {
    if (c.size() < 2 || c.size() > 71 || c.front().t != 30 || c.back().t != 100)
        return false;
    for (size_t i = 0; i < c.size(); ++i)
        if (c[i].v > 100 || (i && (c[i].t <= c[i - 1].t || c[i].v < c[i - 1].v)))
            return false;
    return true;
}

bool valid(const Profile &p) {
    return valid_channels(p.channels) && valid_name(p.name) &&
           std::find(intervals.begin(), intervals.end(), p.seconds) != intervals.end() &&
           std::find(quantizers.begin(), quantizers.end(), p.quant) != quantizers.end() &&
           p.hysteresis >= 1 && p.hysteresis <= max_hysteresis &&
           std::find(rise_delays.begin(), rise_delays.end(), p.rise) != rise_delays.end() && valid_curve(p.cpu) && valid_curve(p.gpu);
}

void move_point(Curve &c, size_t i, unsigned t, unsigned v) {
    if (i >= c.size())
        throw std::invalid_argument("Curve point");
    c[i].t = i == 0 ? 30 : i + 1 == c.size() ? 100 : std::clamp(t, c[i - 1].t + 1, c[i + 1].t - 1);
    c[i].v = std::clamp(v, i ? c[i - 1].v : 0u, i + 1 < c.size() ? c[i + 1].v : 100u);
}

unsigned interpolate(const Curve &c, unsigned t) {
    if (t <= c.front().t)
        return c.front().v;
    if (t >= c.back().t)
        return c.back().v;
    for (size_t i = 1; i < c.size(); ++i)
        if (t <= c[i].t) {
            auto d = c[i].t - c[i - 1].t;
            return c[i - 1].v + ((c[i].v - c[i - 1].v) * (t - c[i - 1].t) + d / 2) / d;
        }
    return c.back().v;
}

bool add_point(Curve &c, unsigned t, unsigned v) {
    if (t <= 30 || t >= 100)
        return false;
    auto it = std::lower_bound(c.begin(), c.end(), t, [](Point p, unsigned x) { return p.t < x; });
    if (it->t == t)
        return false;
    auto i = static_cast<size_t>(it - c.begin());
    c.insert(it, {t, std::clamp(v, c[i - 1].v, c[i].v)});
    return true;
}

bool remove_point(Curve &c, size_t i) {
    if (i == 0 || i >= c.size() - 1)
        return false;
    c.erase(c.begin() + static_cast<std::ptrdiff_t>(i));
    return true;
}

unsigned quantize(unsigned v, unsigned q) {
    return std::min(100u, ((v + q - 1) / q) * q);
}

Table compile(const Curve &c, unsigned q) {
    Table out{};
    for (unsigned t = 30; t <= 100; ++t)
        out[t - 30] = static_cast<uint8_t>(quantize(interpolate(c, t), q));
    return out;
}

unsigned Control::sample(unsigned t) {
    auto lookup = [&](unsigned x) { return static_cast<unsigned>(table[std::clamp(x, 30u, 100u) - 30]); };
    auto wanted = lookup(t);
    if (!initialized)
        recent.clear();
    recent.push_back(t);
    if (recent.size() > rise + 1)
        recent.erase(recent.begin());
    if (initialized && wanted > last) {
        // Solo se sube hasta lo que se ha sostenido durante todo el filtro.
        wanted = std::max(last, lookup(*std::min_element(recent.begin(), recent.end())));
    } else if (initialized && wanted < last)
        wanted = std::min(last, lookup(std::min(t, 100u) + h));
    last = wanted;
    initialized = true;
    return wanted;
}

unsigned number(std::string_view s) {
    unsigned v = 0;
    auto r = std::from_chars(s.data(), s.data() + s.size(), v);
    if (r.ec != std::errc{} || r.ptr != s.data() + s.size())
        throw std::runtime_error("Thermal number");
    return v;
}

std::string_view take(std::string_view &s, char sep) {
    auto pos = s.find(sep);
    if (pos == s.npos)
        throw std::runtime_error("Thermal separator");
    auto result = s.substr(0, pos);
    s.remove_prefix(pos + 1);
    return result;
}

std::string encode_curve(const Curve &c) {
    std::string s;
    for (auto p : c) {
        if (!s.empty())
            s += ',';
        s += std::to_string(p.t) + ":" + std::to_string(p.v);
    }
    return s;
}

Curve decode_curve(std::string_view s, bool legacy) {
    Curve c;
    while (!s.empty()) {
        auto pos = s.find(',');
        auto p = s.substr(0, pos);
        if (legacy)
            c.push_back({30 + 10 * static_cast<unsigned>(c.size()), number(p)});
        else {
            auto t = number(take(p, ':'));
            c.push_back({t, number(p)});
        }
        if (pos == s.npos)
            break;
        s.remove_prefix(pos + 1);
        if (s.empty())
            throw std::runtime_error("Thermal curve");
    }
    if (legacy) {
        if (c.size() != 6)
            throw std::runtime_error("Legacy curve");
        c.push_back({100, c.back().v});
    }
    if (!valid_curve(c))
        throw std::runtime_error("Thermal curve");
    return c;
}

Profile decode_profile(std::string_view s) {
    Profile p;
    auto config = take(s, '|');
    bool legacy = config.find(',') == config.npos;
    if (legacy) {
        auto m = number(config);
        if (m < 1 || m > 10)
            throw std::runtime_error("Thermal minutes");
        p.seconds = m * 60;
    } else {
        p.seconds = number(take(config, ','));
        p.quant = number(take(config, ','));
        auto pos = config.find(',');
        if (pos == config.npos)
            p.hysteresis = number(config);
        else {
            p.hysteresis = number(take(config, ','));
            // El quinto campo es opcional: los perfiles anteriores toman el valor por defecto.
            if (config.find(',') == config.npos)
                p.channels = number(config);
            else {
                p.channels = number(take(config, ','));
                // Las rampas son opcionales: los perfiles anteriores usan 10 y 2.
                if (config.find(',') == config.npos)
                    p.rise = number(config);
                else {
                    p.rise = number(take(config, ','));
                    // Los dos campos de rampa de versiones anteriores se aceptan e ignoran.
                    if (config.find(',') != config.npos) {
                        (void)number(take(config, ','));
                        (void)number(config);
                    }
                }
            }
        }
    }
    p.name = std::string(take(s, '|'));
    p.cpu = decode_curve(take(s, '|'), legacy);
    p.gpu = decode_curve(s, legacy);
    if (!valid(p))
        throw std::runtime_error("Thermal profile");
    return p;
}

std::string encode_profile(const Profile &p) {
    if (!valid(p))
        throw std::runtime_error("Thermal profile");
    return std::to_string(p.seconds) + "," + std::to_string(p.quant) + "," + std::to_string(p.hysteresis) +
           "," + std::to_string(p.channels) + "," + std::to_string(p.rise) + "|" + p.name + "|" +
           encode_curve(p.cpu) + "|" + encode_curve(p.gpu);
}

std::string encode(const Settings &s) {
    if (s.selected >= 4)
        throw std::runtime_error("Thermal slot");
    std::string out = "Selected=" + std::to_string(s.selected) + "\n";
    for (unsigned i = 0; i < 4; ++i)
        out += "Slot" + std::to_string(i + 1) + "=" + encode_profile(s.slots[i]) + "\n";
    for (unsigned i = 0; i < 4; ++i)
        if (!s.archived[i].empty()) {
            out += "Archive" + std::to_string(i + 5) + "=" + encode_profile(decode_profile(s.archived[i])) + "\n";
        }
    return out;
}

Settings decode(std::string_view s) {
    Settings out;
    unsigned seen = 0;
    while (!s.empty()) {
        auto line = take(s, '\n');
        auto key = take(line, '=');
        if (key == "Selected") {
            if (seen & 1)
                throw std::runtime_error("Duplicate thermal selection");
            seen |= 1;
            auto n = number(line);
            if (n >= 8)
                throw std::runtime_error("Thermal slot");
            out.selected = n < 4 ? n : 0;
            continue;
        }
        bool slot = key.size() == 5 && key.substr(0, 4) == "Slot",
             archive = key.size() == 8 && key.substr(0, 7) == "Archive";
        if ((!slot && !archive) || key.back() < '1' || key.back() > '8' || (archive && key.back() < '5'))
            throw std::runtime_error("Thermal key");
        unsigned i = static_cast<unsigned>(key.back() - '1'), bit = 2u << i;
        if (seen & bit)
            throw std::runtime_error("Duplicate thermal slot");
        seen |= bit;
        auto p = decode_profile(line);
        if (i < 4) {
            if (line.substr(0, line.find('|')).find(',') == std::string_view::npos &&
                p.name == "Perfil " + std::to_string(i + 1))
                p.name = names[i];
            out.slots[i] = std::move(p);
        } else
            out.archived[i - 4] = std::string(line);
    }
    if ((seen & 31) != 31)
        throw std::runtime_error("Missing thermal settings");
    return out;
}
}
