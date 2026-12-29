#pragma once
#include "spatial_audio_model.hpp"
#include <windows.h>
#include <bcrypt.h>
#include <objbase.h>
#include <mmreg.h>
#include <wrl/client.h>
#include <vector>
#include <string>
#include <optional>
#include <algorithm>
#include <utility>

namespace spatial_audio {
// Private ABI: gated before loading the reader, and again immediately before writing.
// Evaluate capabilities per endpoint; new transports require native validation.
struct Format {
    GuidBytes id{};
    std::wstring name;
};

struct View {
    std::wstring endpoint, status;
    std::vector<Format> formats;
    GuidBytes selected{};
    bool readable = false, writable = false;
};

struct Reading {
    Settings settings{};
    std::vector<Descriptor> descriptors;
    GuidBytes selected{};
};

struct File {
    HANDLE h = INVALID_HANDLE_VALUE;

    ~File();
};

struct Algorithm {
    BCRYPT_ALG_HANDLE h{};

    ~Algorithm();
};

struct Hash {
    BCRYPT_HASH_HANDLE h{};

    ~Hash();
};

std::wstring system_path(const wchar_t *name);

bool hash_matches(const wchar_t *name, const wchar_t *expected);

bool compatible();

template <class F> inline F method(IUnknown *p, unsigned slot) noexcept {
    return reinterpret_cast<F>((*reinterpret_cast<void ***>(p))[slot]);
}

using CreateReader = HRESULT(WINAPI *)(LPCWSTR, void *, IUnknown **);
using ReadCount = HRESULT(STDMETHODCALLTYPE *)(IUnknown *, std::uint32_t *);
using ReadSettings = HRESULT(STDMETHODCALLTYPE *)(IUnknown *, void *, void *, std::uint32_t);
using ReadGuid = HRESULT(STDMETHODCALLTYPE *)(IUnknown *, GUID *);
using WriteSettings = HRESULT(STDMETHODCALLTYPE *)(IUnknown *, LPCWSTR, void *, WAVEFORMATEX *);
inline constexpr GUID policy_class{
    0x870af99c, 0x171d, 0x4f9e, {0xaf, 0x0d, 0xe6, 0x3d, 0xf4, 0x0c, 0x2b, 0xc9}};
inline constexpr GUID policy_iid{
    0xe8478600, 0xa74b, 0x4b3a, {0xa9, 0x6b, 0x1f, 0xc3, 0xe7, 0x96, 0xfc, 0x46}};

class Controller {
    HMODULE library{};
    CreateReader create{};
    bool checked = false, write_fault = false;
    std::wstring endpoint, message;
    std::optional<Reading> last;
    std::optional<GuidBytes> confirmed;

    bool initialize();

    std::optional<Reading> read(const std::wstring &id);

    static const Descriptor *find(const Reading &r, const GuidBytes &id);

    static bool can_write(const Reading &r);

    static bool verify(const Reading &r, const GuidBytes &id);

    static HRESULT write(IUnknown *p, const std::wstring &endpoint, Settings s);

public:
    Controller() = default;
    Controller(const Controller &) = delete;
    Controller &operator=(const Controller &) = delete;

    ~Controller();

    void bind(std::wstring id);

    View refresh();

    void select(const std::wstring &captured, const GuidBytes &target);
};
}
