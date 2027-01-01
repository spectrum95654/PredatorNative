#include "preferences_model.hpp"

namespace preferences_model {

std::string encode(const Settings &s) {
    if (!predator::cooling::valid(s.cooling))
        throw std::runtime_error("Invalid cooling preferences");
    return "[General]\nSchemaVersion=3\nThermalAtLogon=" + std::to_string(s.thermal_at_logon) +
           "\nThermalSync=" + std::to_string(s.thermal_sync) + "\n[RGB]\n" + rgb::encode(s.lighting) + "[Hotkeys]\n" +
           hotkeys_model::encode(s.hotkeys) + "[Thermal]\n" + thermal_model::encode(s.thermal) +
           "[CpuPower]\n" + cpu_presets::encode(s.cpu) +
           "[Cooling]\nCpuSpeed=" + std::to_string(s.cooling.cpu) +
           "\nGpuSpeed=" + std::to_string(s.cooling.gpu) + "\nManualMask=" + std::to_string(s.cooling.mask) +
           "\nCloseOnBlur=" + (s.cooling_close_on_blur ? "1" : "0") + "\n";
}

Settings decode(std::string_view text) {
    Settings s;
    std::array<std::string, 6> body;
    int section = -1;
    bool recognized = false;
    while (!text.empty()) {
        auto end = text.find('\n');
        auto line = text.substr(0, end);
        text = end == text.npos ? std::string_view{} : text.substr(end + 1);
        if (!line.empty() && line.back() == '\r')
            line.remove_suffix(1);
        if (line.empty() || line.front() == ';' || line.front() == '#')
            continue;
        if (line.front() == '[') {
            section = -1;
            if (line == "[Window]") {
                recognized = true;
                continue;
            }
            constexpr std::string_view names[] = {"[General]", "[RGB]",      "[Hotkeys]",
                                                  "[Thermal]", "[CpuPower]", "[Cooling]"};
            for (int i = 0; i < 6; ++i)
                if (line == names[i]) {
                    section = i;
                    recognized = true;
                    break;
                }
        } else if (section >= 0) {
            body[section].append(line);
            body[section] += '\n';
        }
    }
    if (!recognized)
        throw std::runtime_error("Unrecognized settings");
    auto lines = [](std::string_view text, auto fn) {
        while (!text.empty()) {
            auto end = text.find('\n');
            auto line = text.substr(0, end);
            text = end == text.npos ? std::string_view{} : text.substr(end + 1);
            if (!line.empty())
                fn(line);
        }
    };
    lines(body[0], [&](auto l) {
        if (l.substr(0, 14) == "SchemaVersion=" && l != "SchemaVersion=3")
            throw std::runtime_error("Unsupported settings schema");
        if (l == "ThermalAtLogon=1")
            s.thermal_at_logon = true;
        if (l == "ThermalSync=1")
            s.thermal_sync = true;
    });
    s.lighting = rgb::decode(body[1], true);
    s.hotkeys = hotkeys_model::decode(body[2]);
    s.thermal = thermal_model::decode(body[3]);
    lines(body[4], [&](auto l) {
        try {
            if (l.substr(0, 9) == "Selected=" && l.size() == 10 && l[9] >= '0' && l[9] <= '8')
                s.cpu.selected = l[9] - '0';
            else if (l.substr(0, 8) == "Custom1=")
                s.cpu.custom[0] = cpu_presets::parse_owned(l.substr(8));
            else if (l.substr(0, 8) == "Custom2=")
                s.cpu.custom[1] = cpu_presets::parse_owned(l.substr(8));
        } catch (const std::exception &) {}
    });
    lines(body[5], [&](auto l) {
        auto pos = l.find('=');
        if (pos == l.npos)
            return;
        unsigned n = 0;
        auto v = l.substr(pos + 1);
        auto r = std::from_chars(v.data(), v.data() + v.size(), n);
        if (r.ec != std::errc{} || r.ptr != v.data() + v.size())
            return;
        auto k = l.substr(0, pos);
        if (k == "CpuSpeed" && n <= 100)
            s.cooling.cpu = n;
        else if (k == "GpuSpeed" && n <= 100)
            s.cooling.gpu = n;
        else if (k == "ManualMask" && n >= 1 && n <= 3)
            s.cooling.mask = n;
        else if (k == "CloseOnBlur" && n <= 1)
            s.cooling_close_on_blur = n != 0;
    });
    return s;
}
}
