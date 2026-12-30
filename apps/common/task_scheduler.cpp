#include "task_scheduler.hpp"
#include <sddl.h>
#include <objbase.h>
#include <oleauto.h>
#include <new>
#include <stdexcept>
#include <vector>

namespace native_tasks {
namespace {
using Microsoft::WRL::ComPtr;

struct Bstr {
    BSTR p;

    explicit Bstr(const std::wstring &s) : p(SysAllocString(s.c_str())) {
        if (!p)
            throw std::bad_alloc();
    }

    ~Bstr() {
        SysFreeString(p);
    }

    operator BSTR() const {
        return p;
    }
};

struct Handle {
    HANDLE h{};

    ~Handle() {
        if (h)
            CloseHandle(h);
    }
};

void check(HRESULT hr, const char *text) {
    if (FAILED(hr))
        throw std::runtime_error(text);
}

bool missing(HRESULT hr) {
    return hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) || hr == HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND);
}

std::wstring name(Kind kind, const std::wstring &user) {
    return std::wstring(kind == Kind::RestoreRgb ? L"PredatorRGB-Restore-" : L"PredatorHotkeys-") + user;
}

ComPtr<ITaskFolder> folder() {
    ComPtr<ITaskService> service;
    check(CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER,
                           IID_PPV_ARGS(service.GetAddressOf())),
          "Task Scheduler");
    VARIANT v{};
    check(service->Connect(v, v, v, v), "Conectar tareas");
    ComPtr<ITaskFolder> f;
    check(service->GetFolder(Bstr(L"\\"), f.GetAddressOf()), "Carpeta tareas");
    return f;
}

std::wstring escape(const std::wstring &s) {
    std::wstring r;
    for (auto c : s) {
        switch (c) {
        case L'&':
            r += L"&amp;";
            break;
        case L'<':
            r += L"&lt;";
            break;
        case L'>':
            r += L"&gt;";
            break;
        case L'\"':
            r += L"&quot;";
            break;
        case L'\'':
            r += L"&apos;";
            break;
        default:
            r += c;
        }
    }
    return r;
}
}

std::wstring user_sid() {
    Handle token;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token.h))
        throw std::runtime_error("Token");
    DWORD n{};
    GetTokenInformation(token.h, TokenUser, nullptr, 0, &n);
    if (!n)
        throw std::runtime_error("SID size");
    std::vector<BYTE> b(n);
    if (!GetTokenInformation(token.h, TokenUser, b.data(), n, &n))
        throw std::runtime_error("SID");
    PWSTR p{};
    if (!ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER *>(b.data())->User.Sid, &p))
        throw std::runtime_error("SID texto");

    struct Free {
        PWSTR p;

        ~Free() {
            LocalFree(p);
        }
    } free{p};

    return p;
}

ComPtr<IRegisteredTask> find(Kind kind) {
    auto f = folder();
    ComPtr<IRegisteredTask> t;
    auto hr = f->GetTask(Bstr(name(kind, user_sid())), t.GetAddressOf());
    if (missing(hr))
        return {};
    check(hr, "Leer tarea");
    return t;
}

bool enabled(Kind kind) {
    auto t = find(kind);
    if (!t)
        return false;
    VARIANT_BOOL b{};
    check(t->get_Enabled(&b), "Estado tarea");
    return b == VARIANT_TRUE;
}

void configure(Kind kind, bool enable, const std::filesystem::path &executable) {
    auto f = folder();
    const auto u = user_sid(), task_name = name(kind, u);
    if (!enable) {
        auto hr = f->DeleteTask(Bstr(task_name), 0);
        if (!missing(hr))
            check(hr, "Eliminar tarea");
        return;
    }
    const bool rgb = kind == Kind::RestoreRgb;
    const auto xml =
        L"<Task version=\"1.4\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\">"
        L"<Triggers><LogonTrigger><Enabled>true</Enabled><UserId>" +
        u + L"</UserId>" + (rgb ? L"<Delay>PT10S</Delay>" : L"") +
        L"</LogonTrigger></Triggers><Principals><Principal id=\"User\"><UserId>" + u +
        L"</UserId><LogonType>InteractiveToken</LogonType><RunLevel>HighestAvailable</RunLevel></Principal></Principals>"
        L"<Settings><MultipleInstancesPolicy>IgnoreNew</MultipleInstancesPolicy><DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries>"
        L"<StopIfGoingOnBatteries>false</StopIfGoingOnBatteries><AllowHardTerminate>true</AllowHardTerminate><StartWhenAvailable>false</StartWhenAvailable>"
        L"<Enabled>true</Enabled><ExecutionTimeLimit>" +
        (rgb ? L"PT2M" : L"PT0S") +
        L"</ExecutionTimeLimit></Settings>"
        L"<Actions Context=\"User\"><Exec><Command>" +
        escape(executable.wstring()) + L"</Command><Arguments>" + (rgb ? L"--restore" : L"--hotkeys") +
        L"</Arguments></Exec></Actions></Task>";
    Bstr user(u);
    VARIANT id{}, empty{};
    id.vt = VT_BSTR;
    id.bstrVal = user.p;
    ComPtr<IRegisteredTask> t;
    check(f->RegisterTask(Bstr(task_name), Bstr(xml), TASK_CREATE_OR_UPDATE, id, empty,
                          TASK_LOGON_INTERACTIVE_TOKEN, empty, t.GetAddressOf()),
          "Registrar tarea");
}

void run(Kind kind) {
    auto t = find(kind);
    if (!t)
        throw std::runtime_error("Tarea ausente");
    VARIANT v{};
    ComPtr<IRunningTask> r;
    check(t->Run(v, r.GetAddressOf()), "Iniciar tarea");
}

void stop(Kind kind) {
    auto t = find(kind);
    if (t) {
        auto hr = t->Stop(0);
        if (FAILED(hr) && hr != SCHED_E_TASK_NOT_RUNNING)
            check(hr, "Detener tarea");
    }
}
}
