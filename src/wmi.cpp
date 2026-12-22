#include "predator/wmi.hpp"
#include <stdexcept>
#include <sstream>
#include <cwchar>
#include <utility>
#include <new>
#include <algorithm>

namespace predator {
namespace {
struct Bstr {
    BSTR v;

    explicit Bstr(const wchar_t *s) : v(SysAllocString(s)) {
        if (!v)
            throw std::bad_alloc();
    }

    ~Bstr() {
        SysFreeString(v);
    }

    operator BSTR() const {
        return v;
    }

    Bstr(const Bstr &) = delete;
};

struct Var {
    VARIANT v;

    Var() {
        VariantInit(&v);
    }

    ~Var() {
        VariantClear(&v);
    }

    Var(const Var &) = delete;
};

// This is a wait budget for the result, not cancellation of the provider.
WmiObject read_method(IWbemServices *svc, const wchar_t *path, const wchar_t *method, IWbemClassObject *in) {
    ComPtr<IWbemCallResult> pending;
    WmiObject out;
    hr_check(svc->ExecMethod(Bstr(path), Bstr(method), WBEM_FLAG_RETURN_IMMEDIATELY, nullptr, in, nullptr,
                             pending.GetAddressOf()),
             "WMI read submit");
    if (!pending)
        throw std::runtime_error("WMI read result missing");
    hr_check(CoSetProxyBlanket(pending.Get(), RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr,
                               RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE),
             "WMI result proxy");
    auto hr = pending->GetResultObject(5000, out.GetAddressOf());
    if (hr == WBEM_S_TIMEDOUT)
        throw std::runtime_error("WMI read result timeout");
    hr_check(hr, "WMI read result");
    return out;
}

}

void hr_check(HRESULT hr, const char *op) {
    if (FAILED(hr)) {
        std::ostringstream s;
        s << op << ": HRESULT 0x" << std::hex << static_cast<unsigned long>(hr);
        throw std::runtime_error(s.str());
    }
}

ComSession::ComSession() {
    hr_check(CoInitializeEx(nullptr, COINIT_MULTITHREADED), "CoInitializeEx");
    auto r = CoInitializeSecurity(nullptr, -1, nullptr, nullptr, RPC_C_AUTHN_LEVEL_DEFAULT,
                                  RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE, nullptr);
    if (FAILED(r) && r != RPC_E_TOO_LATE) {
        CoUninitialize();
        hr_check(r, "CoInitializeSecurity");
    }
}

ComSession::~ComSession() {
    CoUninitialize();
}

Wmi::Wmi(const wchar_t *ns) {
    ComPtr<IWbemLocator> loc;
    hr_check(
        CoCreateInstance(CLSID_WbemLocator, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(loc.GetAddressOf())),
        "WbemLocator");
    hr_check(loc->ConnectServer(Bstr(ns), nullptr, nullptr, nullptr, WBEM_FLAG_CONNECT_USE_MAX_WAIT, nullptr,
                                nullptr, svc_.GetAddressOf()),
             "ConnectServer");
    hr_check(CoSetProxyBlanket(svc_.Get(), RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr,
                               RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE),
             "ProxyBlanket");
}

std::vector<WmiObject> Wmi::query(const std::wstring &q) const {
    ComPtr<IEnumWbemClassObject> en;
    hr_check(svc_->ExecQuery(Bstr(L"WQL"), Bstr(q.c_str()),
                             WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY, nullptr,
                             en.GetAddressOf()),
             "ExecQuery");
    hr_check(CoSetProxyBlanket(en.Get(), RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr, RPC_C_AUTHN_LEVEL_CALL,
                               RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE),
             "WMI enumerator proxy");
    std::vector<WmiObject> out;
    const auto start = GetTickCount64();
    for (;;) {
        const auto elapsed = GetTickCount64() - start;
        if (elapsed >= 10000)
            throw std::runtime_error("WMI enumeration deadline");
        WmiObject obj;
        ULONG n = 0;
        auto hr =
            en->Next(static_cast<LONG>((std::min)(5000ULL, 10000ULL - elapsed)), 1, obj.GetAddressOf(), &n);
        hr_check(hr, "WMI Next");
        if (hr == WBEM_S_TIMEDOUT)
            throw std::runtime_error("WMI timeout");
        if (!n)
            break;
        out.push_back(std::move(obj));
    }
    return out;
}

std::wstring wmi_text(IWbemClassObject *o, const wchar_t *name) {
    Var v;
    hr_check(o->Get(name, 0, &v.v, nullptr, nullptr), "WMI property");
    if (v.v.vt != VT_BSTR || !v.v.bstrVal)
        throw std::runtime_error("Expected WMI string");
    return v.v.bstrVal;
}

uint64_t wmi_number(IWbemClassObject *o, const wchar_t *name) {
    Var v;
    hr_check(o->Get(name, 0, &v.v, nullptr, nullptr), "WMI numeric property");
    switch (v.v.vt) {
    case VT_UI1:
        return v.v.bVal;
    case VT_UI2:
        return v.v.uiVal;
    case VT_I4:
        return static_cast<uint32_t>(v.v.lVal);
    case VT_UI4:
        return v.v.ulVal;
    case VT_UI8:
        return v.v.ullVal;
    case VT_BSTR: {
        if (!v.v.bstrVal || !*v.v.bstrVal)
            break;
        std::wstring s(v.v.bstrVal);
        if (s.find_first_not_of(L"0123456789") != std::wstring::npos)
            break;
        return std::stoull(s);
    }
    default:
        break;
    }
    throw std::runtime_error("Unexpected WMI number");
}
uint64_t Wmi::acer_call(const wchar_t *cls, const wchar_t *method, uint64_t value, bool write,
                        const wchar_t *output) const try {
    WmiObject def, inSig, in, out;
    if (cached_class_ != cls || !cached_def_ || cached_path_.empty()) {
        auto instances = query(std::wstring(L"SELECT * FROM ") + cls + L" WHERE Active = TRUE");
        WmiObject selected;
        for (auto &o : instances) {
            if (wmi_text(o.Get(), L"InstanceName") == L"ACPI\\PNP0C14\\APGe_0") {
                if (selected)
                    throw std::runtime_error("Duplicate APGe");
                selected = o;
            }
        }
        if (!selected)
            throw std::runtime_error("APGe instance missing");
        auto path = wmi_text(selected.Get(), L"__PATH");
        hr_check(svc_->GetObject(Bstr(cls), 0, nullptr, def.GetAddressOf(), nullptr), "WMI class");
        cached_class_ = cls;
        cached_path_ = std::move(path);
        cached_def_ = def;
    } else
        def = cached_def_;
    const auto &path = cached_path_;
    hr_check(def->GetMethod(method, 0, inSig.GetAddressOf(), nullptr), "WMI method");
    if (!inSig)
        throw std::runtime_error("No method input");
    hr_check(inSig->SpawnInstance(0, in.GetAddressOf()), "WMI input");
    hr_check(inSig->BeginEnumeration(WBEM_FLAG_NONSYSTEM_ONLY), "WMI enumerate");
    std::wstring param;
    unsigned count = 0;
    CIMTYPE type = 0;
    for (;;) {
        BSTR n = nullptr;
        CIMTYPE t = 0;
        auto hr = inSig->Next(0, &n, nullptr, &t, nullptr);
        if (hr == WBEM_S_NO_MORE_DATA) {
            SysFreeString(n);
            break;
        }
        if (FAILED(hr)) {
            SysFreeString(n);
            hr_check(hr, "WMI input next");
        }
        if (n) {
            param = n;
            SysFreeString(n);
        }
        type = t;
        ++count;
    }
    hr_check(inSig->EndEnumeration(), "WMI enumeration end");
    const bool usb_write =
        write && std::wstring(cls) == L"APGeAction" && std::wstring(method) == L"SetFunction";
    if (count != 1 || !(type == (write ? CIM_UINT64 : CIM_UINT32) || (usb_write && type == CIM_UINT32)) ||
        (type == CIM_UINT32 && value > 0xffffffffULL))
        throw std::runtime_error("Unexpected Acer method signature");
    Var v;
    if (type == CIM_UINT64) {
        v.v.vt = VT_BSTR;
        v.v.bstrVal = SysAllocString(std::to_wstring(value).c_str());
        if (!v.v.bstrVal)
            throw std::bad_alloc();
    } else {
        v.v.vt = VT_I4;
        v.v.lVal = static_cast<LONG>(value);
    }
    hr_check(in->Put(param.c_str(), 0, &v.v, 0), "WMI input put");
    if (write)
        hr_check(svc_->ExecMethod(Bstr(path.c_str()), Bstr(method), 0, nullptr, in.Get(), out.GetAddressOf(),
                                  nullptr),
                 "Acer method");
    else
        out = read_method(svc_.Get(), path.c_str(), method, in.Get());
    if (!out)
        throw std::runtime_error("No Acer response");
    if (std::wcscmp(cls, L"AcerGamingFunction") == 0 &&
        (std::wcscmp(method, L"GetGamingFanBehavior") == 0 ||
         std::wcscmp(method, L"SetGamingFanBehavior") == 0 ||
         std::wcscmp(method, L"GetGamingFanSpeed") == 0 || std::wcscmp(method, L"SetGamingFanSpeed") == 0 ||
         std::wcscmp(method, L"GetGamingSysInfo") == 0)) {
        Var status;
        auto hr = out->Get(L"ReturnValue", 0, &status.v, nullptr, nullptr);
        if (hr != WBEM_E_NOT_FOUND) {
            hr_check(hr, "Acer return status");
            if (status.v.vt == VT_BOOL && status.v.boolVal != VARIANT_TRUE)
                throw std::runtime_error("Acer method returned false");
        }
    }
    auto raw = wmi_number(out.Get(), output);
    if (write ? raw != 0 : (raw & 255) != 0)
        throw std::runtime_error("Acer returned error");
    return raw;
} catch (...) {
    cached_class_.clear();
    cached_path_.clear();
    cached_def_.Reset();
    throw;
}

namespace {
std::wstring battery_path(const Wmi &w) {
    auto rows = w.query(L"SELECT * FROM BatteryControl WHERE Active = TRUE");
    std::wstring path;
    for (auto &o : rows) {
        if (wmi_text(o.Get(), L"InstanceName") == L"ACPI\\PNP0C14\\APGe_0") {
            if (!path.empty())
                throw std::runtime_error("Duplicate BatteryControl");
            path = wmi_text(o.Get(), L"__PATH");
        }
    }
    if (path.empty())
        throw std::runtime_error("BatteryControl missing");
    return path;
}

void signature(IWbemClassObject *sig, const wchar_t *name, CIMTYPE expected) {
    CIMTYPE t = 0;
    hr_check(sig->Get(name, 0, nullptr, &t, nullptr), "Battery input signature");
    if (t != expected)
        throw std::runtime_error("Unexpected BatteryControl input type; no write");
}

void put_byte(IWbemClassObject *obj, const wchar_t *name, unsigned value) {
    Var v;
    v.v.vt = VT_UI1;
    v.v.bVal = static_cast<BYTE>(value);
    hr_check(obj->Put(name, 0, &v.v, 0), "Battery byte input");
}

void put_zeros(IWbemClassObject *obj, const wchar_t *name, unsigned n) {
    Var v;
    v.v.vt = VT_ARRAY | VT_UI1;
    v.v.parray = SafeArrayCreateVector(VT_UI1, 0, n);
    if (!v.v.parray)
        throw std::bad_alloc();
    for (LONG i = 0; i < static_cast<LONG>(n); ++i) {
        BYTE b = 0;
        hr_check(SafeArrayPutElement(v.v.parray, &i, &b), "Battery reserved array");
    }
    hr_check(obj->Put(name, 0, &v.v, 0), "Battery array input");
}

std::vector<uint8_t> bytes(IWbemClassObject *obj, const wchar_t *name, unsigned expected) {
    Var v;
    hr_check(obj->Get(name, 0, &v.v, nullptr, nullptr), "Battery array output");
    if (v.v.vt != (VT_ARRAY | VT_UI1) || !v.v.parray || SafeArrayGetDim(v.v.parray) != 1)
        throw std::runtime_error("Battery output array type");
    LONG lo = 0, hi = 0;
    hr_check(SafeArrayGetLBound(v.v.parray, 1, &lo), "array lower");
    hr_check(SafeArrayGetUBound(v.v.parray, 1, &hi), "array upper");
    if (hi < lo || static_cast<unsigned long>(hi - lo + 1) != expected)
        throw std::runtime_error("Battery output length");
    std::vector<uint8_t> out;
    for (LONG i = lo; i <= hi; ++i) {
        BYTE b = 0;
        hr_check(SafeArrayGetElement(v.v.parray, &i, &b), "array element");
        out.push_back(b);
    }
    return out;
}

WmiObject battery_input(IWbemServices *svc, const wchar_t *method, bool write) {
    WmiObject def, sig, in;
    hr_check(svc->GetObject(Bstr(L"BatteryControl"), 0, nullptr, def.GetAddressOf(), nullptr),
             "Battery class");
    hr_check(def->GetMethod(method, 0, sig.GetAddressOf(), nullptr), "Battery method");
    if (!sig)
        throw std::runtime_error("Battery signature missing");
    signature(sig.Get(), L"uBatteryNo", CIM_UINT8);
    signature(sig.Get(), write ? L"uFunctionMask" : L"uFunctionQuery", CIM_UINT8);
    signature(sig.Get(), write ? L"uReservedIn" : L"uReserved", CIM_UINT8 | CIM_FLAG_ARRAY);
    if (write)
        signature(sig.Get(), L"uFunctionStatus", CIM_UINT8);
    hr_check(sig->BeginEnumeration(WBEM_FLAG_NONSYSTEM_ONLY), "Battery signature enumerate");
    unsigned count = 0;
    for (;;) {
        BSTR name = nullptr;
        auto hr = sig->Next(0, &name, nullptr, nullptr, nullptr);
        SysFreeString(name);
        if (hr == WBEM_S_NO_MORE_DATA)
            break;
        hr_check(hr, "Battery signature next");
        ++count;
    }
    hr_check(sig->EndEnumeration(), "Battery signature end");
    if (count != (write ? 4u : 3u))
        throw std::runtime_error("Battery signature count");
    hr_check(sig->SpawnInstance(0, in.GetAddressOf()), "Battery input instance");
    put_byte(in.Get(), L"uBatteryNo", 1);
    put_byte(in.Get(), write ? L"uFunctionMask" : L"uFunctionQuery", 1);
    put_zeros(in.Get(), write ? L"uReservedIn" : L"uReserved", write ? 5 : 2);
    return in;
}
}

std::optional<double> Wmi::battery_temperature() const {
    auto path = battery_path(*this);
    WmiObject def, sig, in, out;
    hr_check(svc_->GetObject(Bstr(L"BatteryControl"), 0, nullptr, def.GetAddressOf(), nullptr),
             "Battery class");
    hr_check(def->GetMethod(L"GetBattInfoInterface", 0, sig.GetAddressOf(), nullptr),
             "Battery temperature method");
    if (!sig)
        throw std::runtime_error("Battery temperature signature missing");
    signature(sig.Get(), L"uBatteryNo", CIM_UINT32);
    signature(sig.Get(), L"uBatteryInfoIndex", CIM_UINT32);
    hr_check(sig->SpawnInstance(0, in.GetAddressOf()), "Battery temperature input");
    Var number, index;
    number.v.vt = VT_I4;
    number.v.lVal = 1;
    index.v.vt = VT_I4;
    index.v.lVal = 0x08;
    hr_check(in->Put(L"uBatteryNo", 0, &number.v, 0), "Battery number");
    hr_check(in->Put(L"uBatteryInfoIndex", 0, &index.v, 0), "Battery information index");
    out = read_method(svc_.Get(), path.c_str(), L"GetBattInfoInterface", in.Get());
    if (!out)
        return std::nullopt;
    Var ret;
    std::optional<bool> success;
    const HRESULT status = out->Get(L"ReturnValue", 0, &ret.v, nullptr, nullptr);
    // The PHN16-73 DCOM provider returns only uReturn (UInt32).
    // Do not treat a missing status as failure when ExecMethod succeeded.
    if (status != WBEM_E_NOT_FOUND) {
        hr_check(status, "Battery temperature status");
        if (ret.v.vt == VT_BOOL) {
            if (ret.v.boolVal != VARIANT_TRUE && ret.v.boolVal != VARIANT_FALSE)
                return std::nullopt;
            success = ret.v.boolVal == VARIANT_TRUE;
        } else if (ret.v.vt != VT_EMPTY && ret.v.vt != VT_NULL)
            return std::nullopt;
    }
    if (success.has_value() && !*success)
        return std::nullopt;
    return acer_battery_temperature_c(success, wmi_number(out.Get(), L"uReturn"));
}

BatteryLimit Wmi::battery_limit() const {
    auto path = battery_path(*this);
    auto in = battery_input(svc_.Get(), L"GetBatteryHealthControlStatus", false);
    WmiObject out;
    out = read_method(svc_.Get(), path.c_str(), L"GetBatteryHealthControlStatus", in.Get());
    if (!out)
        throw std::runtime_error("Battery output missing");
    auto ret = bytes(out.Get(), L"uReturn", 2);
    auto st = bytes(out.Get(), L"uFunctionStatus", 5);
    auto flags = wmi_number(out.Get(), L"uFunctionList");
    if (ret[0] || ret[1] || !(flags & 1) || flags > 255 || st[0] > 1)
        throw std::runtime_error("Battery response not supported");
    BatteryLimit b{static_cast<unsigned>(flags), {}};
    for (unsigned i = 0; i < 5; ++i)
        b.status[i] = st[i];
    return b;
}

void Wmi::battery_set_limit(bool enabled) const {
    battery_set_function(1, enabled);
}

void Wmi::battery_set_calibration(bool enabled) const {
    battery_set_function(2, enabled);
}

void Wmi::battery_set_function(unsigned mask, bool enabled) const {
    if (mask != 1 && mask != 2)
        throw std::invalid_argument("Battery function");
    auto path = battery_path(*this);
    auto in = battery_input(svc_.Get(), L"SetBatteryHealthControl", true);
    put_byte(in.Get(), L"uFunctionMask", static_cast<uint8_t>(mask));
    put_byte(in.Get(), L"uFunctionStatus", enabled ? 1 : 0);
    WmiObject out;
    hr_check(svc_->ExecMethod(Bstr(path.c_str()), Bstr(L"SetBatteryHealthControl"), 0, nullptr, in.Get(),
                              out.GetAddressOf(), nullptr),
             "Battery write");
    if (!out)
        throw std::runtime_error("Battery write output missing");
    if (wmi_number(out.Get(), L"uReturn") != 0 || wmi_number(out.Get(), L"uReservedOut") != 0)
        throw std::runtime_error("Battery firmware returned error");
}
}
