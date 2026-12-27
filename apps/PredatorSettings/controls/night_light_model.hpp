#pragma once
#include <cstdint>
#include <cstddef>
#include <vector>
#include <optional>
#include <algorithm>

namespace night_light_model {
using Bytes = std::vector<std::uint8_t>;

struct Reader {
    const Bytes &b;
    std::size_t pos = 0, end = 0;

    bool take(unsigned v);

    bool var(std::uint64_t &n);

    bool magic();
};

struct State {
    bool active = false, usable = true;
    std::uint64_t stamp = 0, cause = 0, transition = 0;
};

// Accept only the known, complete CompactBinary v1 state envelope. Unknown fields
// disable the control instead of guessing offsets or losing future fields.
std::optional<State> decode(const Bytes &b);

void append_var(Bytes &b, std::uint64_t n);

Bytes encode(const State &s);

std::optional<Bytes> toggle(const Bytes &b, std::uint64_t filetime, std::uint64_t cloud_stamp);

std::optional<std::uint64_t> cloud_timestamp(const Bytes &b);
}
