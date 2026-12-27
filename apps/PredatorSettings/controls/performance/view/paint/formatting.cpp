#include "canvas.hpp"

namespace performance_popup {

std::wstring temperature(const std::optional<unsigned> &value) {
    return value ? std::to_wstring(*value) + L" °C" : std::wstring(L"—");
}

std::wstring percent_text(const std::optional<unsigned> &value) {
    return value ? std::to_wstring(*value) + L" %" : std::wstring(L"—");
}

std::wstring memory_text(const std::optional<std::uint64_t> &used,
                         const std::optional<std::uint64_t> &total) {
    if (!used || !total || !*total)
        return L"—";
    return Panel::format(L"%.1f", double(*used) / 1073741824.0) + L" / " +
           Panel::format(L"%.0f GB", double(*total) / 1073741824.0);
}

std::wstring speed_text(const std::optional<std::uint64_t> &value) {
    return value ? Panel::format(L"%.1f MB/s", double(*value) / 1e6) : std::wstring(L"—");
}
} // namespace performance_popup
