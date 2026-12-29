#include "controls/windows/modes/night_light_model.hpp"
#include <cassert>
using namespace night_light_model;

int main() {
    // Test the complete strict schema and reject malformed or unknown fields.
    constexpr std::uint64_t ft = 134189894679678896ull;
    State s{};
    s.stamp = 1774515867;
    s.cause = 2;
    s.transition = ft;
    auto b = encode(s);
    auto d = decode(b);
    assert(d && !d->active && d->transition == ft);
    auto on = toggle(b, ft, s.stamp + 5);
    assert(on);
    auto a = decode(*on);
    assert(a && a->active && a->stamp == s.stamp + 6 && a->cause == 2);
    auto off = toggle(*on, ft, a->stamp);
    assert(off && !decode(*off)->active);
    for (std::size_t i = 0; i < b.size(); ++i) {
        Bytes partial(b.begin(), b.begin() + i);
        assert(!decode(partial));
    }
    auto bad = b;
    bad[0] = 0;
    assert(!decode(bad));
    bad = b;
    bad.push_back(0);
    assert(!decode(bad));
    s.usable = false;
    assert(!toggle(encode(s), ft, s.stamp));
    Bytes cloud{0x43, 0x42, 1, 0, 0x0a, 0, 0x26};
    append_var(cloud, s.stamp);
    cloud.push_back(0);
    assert(cloud_timestamp(cloud) == s.stamp);
}
