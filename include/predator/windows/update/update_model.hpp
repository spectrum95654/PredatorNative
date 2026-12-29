#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace predator::windows_update {

struct Update {
    std::wstring title;
    std::wstring id;
    std::wstring description;
    std::wstring kb;
    std::wstring manufacturer;
    std::wstring category;
    std::wstring hardware_id;
    std::wstring provider;
    std::wstring date;
    std::wstring files;
    std::wstring urls;
    std::wstring model;
    std::wstring installed;
    std::wstring downloaded;
    std::wstring license;
    std::wstring auto_select;
    std::wstring uninstallable;
    std::wstring reboot;
    std::uint64_t bytes = 0;
    long revision = 0;
    bool hidden = false;
    bool mandatory = false;
    bool driver = false;
};

struct Result {
    std::vector<Update> rows;
    std::wstring status;
    bool valid = false;
};

} // namespace predator::windows_update
