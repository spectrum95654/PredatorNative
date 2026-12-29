#pragma once
#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>
#include <utility>

namespace audio_display {
// The shared-mode endpoint format is a little-endian WAVEFORMATEX blob.
// For extensible PCM use valid bits, not padding in the sample container.
struct Format {
    unsigned channels = 0, bits = 0, hz = 0;

    explicit operator bool() const noexcept {
        return channels && bits && hz;
    }

    std::uint64_t pcm_bps() const noexcept;
};

Format parse(const unsigned char *p, std::size_t n) noexcept;

std::wstring per_thousand(std::uint64_t value);

std::wstring label(const Format &f);

// Session instance IDs are command targets. Stable IDs are only for visual
// matching; never apply a cached volume to a newly created session.
// Preserve existing order, retain unmatched rows only inside recovery, and
// use the fresh session's real volume/mute and instance ID whenever matched.
template <class Value>
std::vector<std::size_t> match_sessions(const std::vector<Value> &previous, const std::vector<Value> &live) {
    std::vector<bool> used(live.size());
    std::vector<std::size_t> matches(previous.size(), live.size());
    for (std::size_t i = 0; i < previous.size(); ++i)
        for (std::size_t j = 0; j < live.size(); ++j)
            if (!used[j] && previous[i].id == live[j].id) {
                matches[i] = j;
                used[j] = true;
                break;
            }
    for (std::size_t i = 0; i < previous.size(); ++i)
        if (matches[i] == live.size() && !previous[i].stable.empty())
            for (std::size_t j = 0; j < live.size(); ++j)
                if (!used[j] && previous[i].stable == live[j].stable) {
                    matches[i] = j;
                    used[j] = true;
                    break;
                }
    return matches;
}

template <class Value>
std::vector<Value> reconcile(const std::vector<Value> &previous, std::vector<Value> live, bool retain) {
    std::vector<Value> out;
    out.reserve(previous.size() + live.size());
    const auto matches = match_sessions(previous, live);
    std::vector<bool> used(live.size());
    for (auto j : matches)
        if (j < live.size())
            used[j] = true;
    for (std::size_t i = 0; i < previous.size(); ++i) {
        if (matches[i] < live.size())
            out.push_back(std::move(live[matches[i]]));
        else if (retain) {
            auto old = previous[i];
            old.stale = true;
            out.push_back(std::move(old));
        }
    }
    for (std::size_t j = 0; j < live.size(); ++j)
        if (!used[j])
            out.push_back(std::move(live[j]));
    return out;
}
}
