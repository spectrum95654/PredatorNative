#include "cpu_presets.hpp"

namespace cpu_presets {

std::string serialize(const Values &v) {
    if (!valid(v))
        throw std::invalid_argument("CPU preset");
    std::string s;
    for (auto n : v) {
        if (!s.empty())
            s += ',';
        s += std::to_string(n);
    }
    return s;
}

Values parse(std::string_view s) {
    Values v{};
    for (unsigned i = 0; i < v.size(); ++i) {
        auto pos = s.find(',');
        auto t = s.substr(0, pos);
        auto r = std::from_chars(t.data(), t.data() + t.size(), v[i]);
        if (t.empty() || r.ec != std::errc{} || r.ptr != t.data() + t.size() ||
            ((pos == s.npos) != (i == v.size() - 1)))
            throw std::runtime_error("CPU preset format");
        if (pos != s.npos)
            s.remove_prefix(pos + 1);
    }
    if (!valid(v))
        throw std::runtime_error("CPU preset bounds");
    return v;
}

// Save only the twenty owned fields; retain compatibility with old 26-value files.
std::string serialize_owned(const Values &v) {
    if (!valid(v))
        throw std::invalid_argument("CPU preset");
    std::string out;
    for (unsigned i = 0; i < v.size(); ++i)
        if (!dynamic(i)) {
            if (!out.empty())
                out += ',';
            out += std::to_string(v[i]);
        }
    return out;
}

Values parse_owned(std::string_view s) {
    unsigned commas = 0;
    for (auto c : s)
        if (c == ',')
            ++commas;
    if (commas == 25) {
        auto v = parse(s);
        for (unsigned i = 0; i < v.size(); ++i)
            if (dynamic(i))
                v[i] = reference[i];
        return v;
    }
    if (commas != 19)
        throw std::runtime_error("CPU preset format");
    Values v = reference;
    for (unsigned i = 0; i < v.size(); ++i)
        if (!dynamic(i)) {
            auto pos = s.find(',');
            auto t = s.substr(0, pos);
            auto r = std::from_chars(t.data(), t.data() + t.size(), v[i]);
            if (t.empty() || r.ec != std::errc{} || r.ptr != t.data() + t.size())
                throw std::runtime_error("CPU preset format");
            if (pos != s.npos)
                s.remove_prefix(pos + 1);
        }
    if (!valid(v))
        throw std::runtime_error("CPU preset bounds");
    return v;
}

std::string encode(const Settings &s) {
    if (s.selected >= 9)
        throw std::invalid_argument("CPU selection");
    return "Selected=" + std::to_string(s.selected) + "\nCustom1=" + serialize_owned(s.custom[0]) +
           "\nCustom2=" + serialize_owned(s.custom[1]) + "\n";
}
}
