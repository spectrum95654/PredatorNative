#include "wmi_internal.hpp"
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cwchar>
#include <deque>
#include <sstream>
#include <thread>

namespace predator::wmi {

ComApartment::ComApartment() {
    detail::check(CoInitializeEx(nullptr, COINIT_MULTITHREADED), "CoInitializeEx");
    // Process-wide: the first caller decides; RPC_E_TOO_LATE is expected.
    const auto r = CoInitializeSecurity(nullptr, -1, nullptr, nullptr, RPC_C_AUTHN_LEVEL_DEFAULT,
                                        RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE, nullptr);
    if (FAILED(r) && r != RPC_E_TOO_LATE) {
        CoUninitialize();
        detail::check(r, "CoInitializeSecurity");
    }
}

ComApartment::~ComApartment() {
    CoUninitialize();
}

bool LessNoCase::operator()(const std::wstring &a, const std::wstring &b) const noexcept {
    return _wcsicmp(a.c_str(), b.c_str()) < 0;
}

const Value *Object::find(const wchar_t *name) const {
    const auto it = properties.find(name);
    return it == properties.end() ? nullptr : &it->second;
}

std::wstring Object::text(const wchar_t *name) const {
    const auto *v = find(name);
    if (const auto *s = v ? std::get_if<std::wstring>(v) : nullptr)
        return *s;
    throw std::runtime_error("Expected WMI string");
}

uint64_t Object::number(const wchar_t *name) const {
    const auto *v = find(name);
    if (!v)
        throw std::runtime_error("WMI numeric property missing");
    if (const auto *n = std::get_if<uint64_t>(v))
        return *n;
    if (const auto *s = std::get_if<std::wstring>(v)) {
        if (!s->empty() && s->find_first_not_of(L"0123456789") == std::wstring::npos)
            return std::stoull(*s);
    }
    throw std::runtime_error("Unexpected WMI number");
}

const std::vector<uint8_t> *Object::bytes(const wchar_t *name) const {
    const auto *v = find(name);
    return v ? std::get_if<std::vector<uint8_t>>(v) : nullptr;
}
}
