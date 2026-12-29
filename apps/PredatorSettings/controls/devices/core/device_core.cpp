#include "device_core.hpp"

#include <algorithm>
#include <cwctype>
#include <map>
#include <utility>

namespace devices_core {
namespace {

std::wstring canonical(std::wstring value) {
    const auto first = value.find_first_not_of(L" \t\r\n");
    if (first == std::wstring::npos)
        return {};
    const auto last = value.find_last_not_of(L" \t\r\n");
    value = value.substr(first, last - first + 1);
    std::transform(value.begin(), value.end(), value.begin(),
                   [](wchar_t ch) { return static_cast<wchar_t>(std::towupper(ch)); });
    return value;
}

void merge_missing(std::wstring &target, const std::wstring &source) {
    if (target.empty())
        target = source;
}

void merge(DeviceRecord &target, const DeviceRecord &source) {
    merge_missing(target.title, source.title);
    merge_missing(target.detail, source.detail);
    merge_missing(target.manufacturer, source.manufacturer);
    merge_missing(target.driver, source.driver);
    merge_missing(target.hardware_id, source.hardware_id);
    merge_missing(target.instance, source.instance);
    merge_missing(target.container_id, source.container_id);
    merge_missing(target.location, source.location);
    merge_missing(target.service, source.service);
    merge_missing(target.port, source.port);
    if (!target.problem_code)
        target.problem_code = source.problem_code;
    if (target.transport == Transport::Unknown)
        target.transport = source.transport;
    if (target.state == State::Unknown)
        target.state = source.state;
}

bool equivalent(const DeviceRecord &a, const DeviceRecord &b) {
    return a.category == b.category && a.transport == b.transport && a.state == b.state &&
           canonical(a.key) == canonical(b.key) && a.title == b.title && a.detail == b.detail && a.manufacturer == b.manufacturer &&
           a.driver == b.driver && a.hardware_id == b.hardware_id && a.instance == b.instance &&
           a.container_id == b.container_id && a.location == b.location && a.service == b.service &&
           a.port == b.port && a.problem_code == b.problem_code;
}

bool less_record(const DeviceRecord &a, const DeviceRecord &b) {
    if (a.category != b.category)
        return static_cast<unsigned>(a.category) < static_cast<unsigned>(b.category);
    const auto at = canonical(a.title), bt = canonical(b.title);
    if (at != bt)
        return at < bt;
    return canonical(a.key) < canonical(b.key);
}

} // namespace

std::wstring Registry::identity(Category category, const std::wstring &id) {
    return std::to_wstring(static_cast<unsigned>(category)) + L":" + canonical(id);
}

Diff Registry::replace(std::vector<DeviceRecord> snapshot) {
    std::map<std::wstring, std::size_t> positions;
    std::vector<DeviceRecord> normalized;
    normalized.reserve(snapshot.size());

    for (auto &record : snapshot) {
        if (record.key.empty())
            continue;
        const auto key = identity(record.category, record.key);
        const auto found = positions.find(key);
        if (found == positions.end()) {
            positions.emplace(key, normalized.size());
            normalized.push_back(std::move(record));
        } else {
            merge(normalized[found->second], record);
        }
    }

    std::sort(normalized.begin(), normalized.end(), less_record);

    std::map<std::wstring, const DeviceRecord *> previous;
    for (const auto &record : records_)
        previous.emplace(identity(record.category, record.key), &record);

    Diff diff;
    for (const auto &record : normalized) {
        const auto key = identity(record.category, record.key);
        const auto old = previous.find(key);
        if (old == previous.end()) {
            ++diff.added;
        } else {
            if (!equivalent(*old->second, record))
                ++diff.updated;
            previous.erase(old);
        }
    }
    diff.removed = previous.size();
    records_ = std::move(normalized);
    return diff;
}

const DeviceRecord *Registry::find(Category category, const std::wstring &id) const {
    const auto key = identity(category, id);
    const auto found = std::find_if(records_.begin(), records_.end(), [&](const DeviceRecord &record) {
        return identity(record.category, record.key) == key;
    });
    return found == records_.end() ? nullptr : &*found;
}

} // namespace devices_core
