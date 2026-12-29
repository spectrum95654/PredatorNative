#pragma once
#include <windows.h>
#include <stdexcept>

namespace predator {
inline void checked(HRESULT h) {
    if (FAILED(h))
        throw std::runtime_error("Core Audio operation failed");
}
}
