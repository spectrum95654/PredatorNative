#include "hotkeys_model.hpp"

namespace hotkeys_model {

std::string encode(Preferences p) {
    if (!valid(p))
        throw std::invalid_argument("Hotkeys preferences");
    return "profiles=" + std::to_string(p.profiles) + "\neco_threshold=" + std::to_string(p.eco_threshold) +
           "\nturbo_oc=" + (p.turbo_oc ? "1" : "0") + "\n" +
           (p.ac_profile ? "ac_profile=" + std::to_string(p.ac_profile) + "\n" : std::string()) +
           (p.battery_profile ? "battery_profile=" + std::to_string(p.battery_profile) + "\n" : std::string());
}

Preferences decode(std::string_view content) {
    auto end = content.find('\n');
    if (end == content.npos)
        throw std::runtime_error("Invalid Hotkeys settings");
    auto extra = content.substr(end + 1);
    content = content.substr(0, end + 1);
    if (content.size() < 10 || content.size() > 13 || content.substr(0, 9) != "profiles=" ||
        content.back() != '\n')
        throw std::runtime_error("Invalid Hotkeys settings");
    auto value = content.substr(9, content.size() - 10);
    if (value.empty() || value.size() > 2 || value.find_first_not_of("0123456789") != value.npos)
        throw std::runtime_error("Invalid profile mask");
    unsigned n = 0;
    for (char c : value)
        n = n * 10 + static_cast<unsigned>(c - '0');
    Preferences p{n};
    // Optional one-digit lines; removed here so the older parsing stays unchanged.
    std::string rest(extra);
    for (auto [key, field] : {std::pair<std::string_view, unsigned *>{"ac_profile=", &p.ac_profile},
                              {"battery_profile=", &p.battery_profile}}) {
        const auto pos = rest.find(key);
        if (pos == rest.npos)
            continue;
        const auto digit = pos + key.size();
        if (digit + 1 >= rest.size() || rest[digit] < '0' || rest[digit] > '9' || rest[digit + 1] != '\n')
            throw std::runtime_error("Invalid source profile");
        *field = static_cast<unsigned>(rest[digit] - '0');
        rest.erase(pos, key.size() + 2);
    }
    extra = rest;
    // turbo_oc es opcional: los settings.ini anteriores no lo tienen.
    constexpr std::string_view turbo = "turbo_oc=";
    if (const auto pos = extra.find(turbo); pos != extra.npos) {
        const auto line = extra.substr(pos);
        if ((pos && extra[pos - 1] != '\n') || line.size() != turbo.size() + 2 ||
            (line[turbo.size()] != '0' && line[turbo.size()] != '1') || line.back() != '\n')
            throw std::runtime_error("Invalid Turbo overclock");
        p.turbo_oc = line[turbo.size()] == '1';
        extra = extra.substr(0, pos);
    }
    if (!extra.empty()) {
        constexpr std::string_view key = "eco_threshold=";
        if (extra.size() <= key.size() || extra.substr(0, key.size()) != key || extra.back() != '\n')
            throw std::runtime_error("Invalid Eco threshold");
        auto v = extra.substr(key.size(), extra.size() - key.size() - 1);
        if (v.empty() || v.size() > 3 || v.find_first_not_of("0123456789") != v.npos)
            throw std::runtime_error("Invalid Eco threshold");
        p.eco_threshold = 0;
        for (char c : v)
            p.eco_threshold = p.eco_threshold * 10 + static_cast<unsigned>(c - '0');
    }
    p.eco_threshold = predator::normalized_eco_threshold(p.eco_threshold);
    // Turbo ya no se ofrece "Con cargador": un ajuste anterior pasa a "No cambiar".
    if (p.ac_profile == 5)
        p.ac_profile = 0;
    if (!valid(p))
        throw std::runtime_error("Invalid profile mask");
    return p;
}
}
