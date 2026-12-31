#include "gpu_telemetry.hpp"
#include "gpu_model.hpp"
#include <windows.h>
#include <dxgi.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <wrl/client.h>
#include <vector>
#include <cstddef>
#include <limits>

namespace gpu_telemetry {
namespace {
using Microsoft::WRL::ComPtr;

// DXGI inventory revived from v0.4.2; select exactly one NVIDIA adapter
// (this application's target is the PHN16-73, not GPU index zero).
std::optional<DXGI_ADAPTER_DESC1> adapter(bool integrated = false) {
    ComPtr<IDXGIFactory1> f;
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(f.GetAddressOf()))))
        return {};
    std::optional<DXGI_ADAPTER_DESC1> result;
    for (UINT i = 0;; ++i) {
        ComPtr<IDXGIAdapter1> a;
        auto hr = f->EnumAdapters1(i, a.GetAddressOf());
        if (hr == DXGI_ERROR_NOT_FOUND)
            break;
        if (FAILED(hr))
            return {};
        DXGI_ADAPTER_DESC1 d{};
        if (FAILED(a->GetDesc1(&d)))
            continue;
        const bool wanted = integrated ? d.VendorId == 0x8086 || d.VendorId == 0x1002 : d.VendorId == 0x10de;
        if (!wanted || (d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE))
            continue;
        if (integrated)
            return d;
        if (result)
            return {};
        result = d;
    }
    return result;
}

bool valid(DWORD status) {
    return status == PDH_CSTATUS_VALID_DATA || status == PDH_CSTATUS_NEW_DATA;
}

template <class Fn> void array(PDH_HCOUNTER h, DWORD format, Fn fn) {
    if (!h)
        return;
    DWORD bytes = 0, count = 0;
    if (PdhGetFormattedCounterArrayW(h, format, &bytes, &count, nullptr) != PDH_MORE_DATA || !bytes ||
        bytes > 16u * 1024u * 1024u)
        return;
    std::vector<std::max_align_t> buf((bytes + sizeof(std::max_align_t) - 1) / sizeof(std::max_align_t));
    auto *items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W *>(buf.data());
    if (PdhGetFormattedCounterArrayW(h, format, &bytes, &count, items) != ERROR_SUCCESS)
        return;
    for (DWORD i = 0; i < count; ++i)
        if (items[i].szName && valid(items[i].FmtValue.CStatus))
            fn(std::wstring(items[i].szName), items[i].FmtValue);
}
}

struct Meter::Impl {
    PDH_HQUERY query = nullptr;
    PDH_HCOUNTER engine = nullptr, dedicated = nullptr, shared = nullptr;
    std::optional<DXGI_ADAPTER_DESC1> gpu, igpu;

    Impl() {
        gpu = adapter();
        igpu = adapter(true);
        if ((!gpu && !igpu) || PdhOpenQueryW(nullptr, 0, &query) != ERROR_SUCCESS)
            return;
        auto add = [&](const wchar_t *path, PDH_HCOUNTER &counter) {
            if (PdhAddEnglishCounterW(query, path, 0, &counter) != ERROR_SUCCESS)
                counter = nullptr;
        };
        add(L"\\GPU Engine(*)\\Utilization Percentage", engine);
        add(L"\\GPU Adapter Memory(*)\\Dedicated Usage", dedicated);
        add(L"\\GPU Adapter Memory(*)\\Shared Usage", shared);
    }

    ~Impl() {
        if (query)
            PdhCloseQuery(query);
    }
};

Meter::Meter() = default;
Meter::~Meter() = default;

Sample Meter::Read() {
    Sample out;
    try {
        if (!impl_)
            impl_ = std::make_unique<Impl>();
        auto &m = *impl_;
        if (!m.gpu)
            out.native_temperature_answered = true;
        if (!m.gpu && !m.igpu)
            return out;
        if (m.gpu) {
            out.total = m.gpu->DedicatedVideoMemory;
            out.shared_total = m.gpu->SharedSystemMemory;
        }
        if (m.igpu) {
            out.integrated.emplace();
            out.integrated->shared_total = m.igpu->SharedSystemMemory;
        }
        if (!m.query || PdhCollectQueryData(m.query) != ERROR_SUCCESS)
            return out;
        std::vector<std::pair<EngineKey, double>> rows, three_d, decode, encode;
        array(m.engine, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100,
              [&](const std::wstring &name, const PDH_FMT_COUNTERVALUE &v) {
                  if (auto k = parse_engine(name)) {
                      rows.emplace_back(*k, v.doubleValue);
                      if (name.find(L"engtype_3D") != std::wstring::npos)
                          three_d.emplace_back(*k, v.doubleValue);
                      else if (name.find(L"engtype_VideoDecode") != std::wstring::npos)
                          decode.emplace_back(*k, v.doubleValue);
                      else if (name.find(L"engtype_VideoEncode") != std::wstring::npos)
                          encode.emplace_back(*k, v.doubleValue);
                  }
              });
        // Los mismos contadores sirven para las dos GPU; se separan por su LUID.
        auto memory = [&](PDH_HCOUNTER counter, const DXGI_ADAPTER_DESC1 &d) -> std::optional<uint64_t> {
            const auto high = static_cast<uint32_t>(d.AdapterLuid.HighPart),
                       low = static_cast<uint32_t>(d.AdapterLuid.LowPart);
            std::optional<uint64_t> value;
            bool ambiguous = false;
            array(counter, PDH_FMT_LARGE, [&](const std::wstring &name, const PDH_FMT_COUNTERVALUE &v) {
                auto k = parse_memory(name);
                if (!k || k->high != high || k->low != low || k->phys != 0 || v.largeValue < 0)
                    return;
                if (value)
                    ambiguous = true;
                else
                    value = static_cast<uint64_t>(v.largeValue);
            });
            return ambiguous ? std::nullopt : value;
        };
        auto engines = [&](auto &target, const DXGI_ADAPTER_DESC1 &d) {
            const auto high = static_cast<uint32_t>(d.AdapterLuid.HighPart),
                       low = static_cast<uint32_t>(d.AdapterLuid.LowPart);
            target.utilization = busiest(rows, high, low);
            target.three_d = busiest(three_d, high, low);
            target.decode = busiest(decode, high, low);
            target.encode = busiest(encode, high, low);
        };
        if (m.gpu) {
            engines(out, *m.gpu);
            out.used = memory(m.dedicated, *m.gpu);
            out.shared_used = memory(m.shared, *m.gpu);
        }
        if (m.igpu) {
            engines(*out.integrated, *m.igpu);
            out.integrated->shared_used = memory(m.shared, *m.igpu);
        }
    } catch (...) {}
    return out;
}
}
