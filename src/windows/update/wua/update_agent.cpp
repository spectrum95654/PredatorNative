#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "predator/windows/update/wua/update_agent.hpp"

#include <windows.h>
#include <wuapi.h>
#include <wrl/client.h>
#include <oleauto.h>
#include <algorithm>
#include <cstdio>
#include <new>
#include <utility>

using Microsoft::WRL::ComPtr;
using predator::windows_update::Update;
using predator::windows_update::Result;

namespace predator::windows_update::wua {
namespace {

class SearchCallback final : public ISearchCompletedCallback {
    std::atomic_ulong refs_{1};

public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override {
        if (!out)
            return E_POINTER;
        *out = nullptr;
        if (iid == __uuidof(IUnknown) || iid == __uuidof(ISearchCompletedCallback)) {
            *out = static_cast<ISearchCompletedCallback *>(this);
            AddRef();
            return S_OK;
        }
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override {
        return ++refs_;
    }

    ULONG STDMETHODCALLTYPE Release() override {
        const auto value = --refs_;
        if (!value)
            delete this;
        return value;
    }

    HRESULT STDMETHODCALLTYPE Invoke(ISearchJob *, ISearchCompletedCallbackArgs *) override {
        return S_OK;
    }
};

struct Bstr {
    BSTR value = nullptr;
    ~Bstr() { SysFreeString(value); }
    std::wstring str() const { return value ? std::wstring(value, SysStringLen(value)) : L""; }
};

std::wstring hex(HRESULT hr) {
    wchar_t value[32]{};
    swprintf_s(value, _countof(value), L"0x%08lX", static_cast<unsigned long>(hr));
    return value;
}

HRESULT scan(IUpdateSearcher *searcher, bool hidden, std::vector<Update> &out,
             const std::vector<Update> &targets, bool change, bool desired,
             std::wstring &log, std::atomic_bool *cancel) {
    HRESULT hr = searcher->put_IncludePotentiallySupersededUpdates(hidden ? VARIANT_TRUE : VARIANT_FALSE);
    if (FAILED(hr))
        return hr;

    BSTR query = SysAllocString(hidden ? L"IsHidden=1" : L"IsInstalled=0 AND IsHidden=0");
    if (!query)
        return E_OUTOFMEMORY;

    ComPtr<ISearchResult> result;
    if (cancel) {
        ComPtr<ISearchJob> job;
        VARIANT state;
        VariantInit(&state);
        ComPtr<ISearchCompletedCallback> callback;
        callback.Attach(new (std::nothrow) SearchCallback);
        if (!callback) {
            SysFreeString(query);
            return E_OUTOFMEMORY;
        }
        hr = searcher->BeginSearch(query, callback.Get(), state, &job);
        if (SUCCEEDED(hr)) {
            VARIANT_BOOL completed = VARIANT_FALSE;
            bool abort_requested = false;
            while (SUCCEEDED(hr = job->get_IsCompleted(&completed)) && !completed) {
                if (cancel->load(std::memory_order_acquire) && !abort_requested) {
                    job->RequestAbort();
                    abort_requested = true;
                }
                Sleep(100);
            }
            if (SUCCEEDED(hr))
                hr = searcher->EndSearch(job.Get(), &result);
            job->CleanUp();
            if (cancel->load(std::memory_order_acquire))
                hr = HRESULT_FROM_WIN32(ERROR_CANCELLED);
        }
    } else {
        hr = searcher->Search(query, &result);
    }
    SysFreeString(query);
    if (FAILED(hr))
        return hr;

    OperationResultCode code{};
    if (FAILED(hr = result->get_ResultCode(&code)))
        return hr;
    if (code != orcSucceeded)
        return E_FAIL;

    ComPtr<IUpdateCollection> updates;
    if (FAILED(hr = result->get_Updates(&updates)))
        return hr;
    LONG count = 0;
    if (FAILED(hr = updates->get_Count(&count)))
        return hr;

    for (LONG i = 0; i < count; ++i) {
        if (cancel && cancel->load(std::memory_order_acquire))
            return HRESULT_FROM_WIN32(ERROR_CANCELLED);

        ComPtr<IUpdate> item;
        if (FAILED(hr = updates->get_Item(i, &item)))
            return hr;

        Update update;
        Bstr title, description, id;
        ComPtr<IUpdateIdentity> identity;
        VARIANT_BOOL is_hidden = VARIANT_FALSE, mandatory = VARIANT_FALSE;
        UpdateType type{};

        if (FAILED(hr = item->get_Identity(&identity)) ||
            FAILED(hr = identity->get_UpdateID(&id.value)) ||
            FAILED(hr = identity->get_RevisionNumber(&update.revision)) ||
            FAILED(hr = item->get_IsHidden(&is_hidden)) ||
            FAILED(hr = item->get_IsMandatory(&mandatory)) ||
            FAILED(hr = item->get_Title(&title.value)))
            return hr;

        auto flag = [&](HRESULT(STDMETHODCALLTYPE IUpdate::*getter)(VARIANT_BOOL *)) {
            VARIANT_BOOL value = VARIANT_FALSE;
            return SUCCEEDED((item.Get()->*getter)(&value)) ? std::wstring(value ? L"Sí" : L"No")
                                                            : std::wstring();
        };

        update.id = id.str();
        update.title = title.str();
        update.hidden = is_hidden != VARIANT_FALSE;
        update.mandatory = mandatory != VARIANT_FALSE;
        update.installed = flag(&IUpdate::get_IsInstalled);
        update.downloaded = flag(&IUpdate::get_IsDownloaded);
        update.license = flag(&IUpdate::get_EulaAccepted);
        update.auto_select = flag(&IUpdate::get_AutoSelectOnWebSites);
        update.uninstallable = flag(&IUpdate::get_IsUninstallable);
        item->get_Description(&description.value);
        update.description = description.str();
        update.driver = SUCCEEDED(item->get_Type(&type)) && type == utDriver;
        update.category = update.driver ? L"Controlador" : L"Software";

        ComPtr<IUpdate2> update2;
        VARIANT_BOOL reboot = VARIANT_FALSE;
        if (SUCCEEDED(item.As(&update2)) && SUCCEEDED(update2->get_RebootRequired(&reboot)))
            update.reboot = reboot ? L"Sí" : L"No";

        ComPtr<IStringCollection> articles;
        if (SUCCEEDED(item->get_KBArticleIDs(&articles))) {
            LONG n = 0;
            if (SUCCEEDED(articles->get_Count(&n))) {
                for (LONG j = 0; j < n; ++j) {
                    Bstr article;
                    if (SUCCEEDED(articles->get_Item(j, &article.value))) {
                        if (!update.kb.empty())
                            update.kb += L", ";
                        update.kb += L"KB" + article.str();
                    }
                }
            }
        }

        ComPtr<IWindowsDriverUpdate> driver;
        if (SUCCEEDED(item.As(&driver))) {
            Bstr manufacturer, hardware, category;
            driver->get_DriverManufacturer(&manufacturer.value);
            driver->get_DriverHardwareID(&hardware.value);
            driver->get_DriverClass(&category.value);
            update.manufacturer = manufacturer.str();
            update.hardware_id = hardware.str();
            if (!category.str().empty())
                update.category = category.str();
        }

        if (change && std::any_of(targets.begin(), targets.end(), [&](const Update &target) {
                return target.id == update.id && target.revision == update.revision;
            })) {
            const HRESULT change_hr = desired && update.mandatory
                                          ? E_ACCESSDENIED
                                          : item->put_IsHidden(desired ? VARIANT_TRUE : VARIANT_FALSE);
            if (FAILED(change_hr))
                log += update.title + L": " + hex(change_hr) + L"\r\n";
        }

        DECIMAL size{};
        if (SUCCEEDED(item->get_MaxDownloadSize(&size))) {
            double value = 0;
            if (SUCCEEDED(VarR8FromDec(&size, &value)) && value >= 0)
                update.bytes = static_cast<std::uint64_t>(value);
        }

        ComPtr<IUpdateDownloadContentCollection> contents;
        if (SUCCEEDED(item->get_DownloadContents(&contents))) {
            LONG n = 0;
            if (SUCCEEDED(contents->get_Count(&n))) {
                for (LONG j = 0; j < n; ++j) {
                    ComPtr<IUpdateDownloadContent> content;
                    Bstr url;
                    if (SUCCEEDED(contents->get_Item(j, &content)) &&
                        SUCCEEDED(content->get_DownloadUrl(&url.value))) {
                        std::wstring file = url.str();
                        if (!update.urls.empty())
                            update.urls += L"\n";
                        update.urls += file;
                        const auto query_pos = file.find(L'?');
                        if (query_pos != std::wstring::npos)
                            file.resize(query_pos);
                        const auto slash = file.find_last_of(L'/');
                        if (slash != std::wstring::npos)
                            file = file.substr(slash + 1);
                        if (!file.empty()) {
                            if (!update.files.empty())
                                update.files += L"; ";
                            update.files += file;
                        }
                    }
                }
            }
        }

        if (driver) {
            DATE date = 0;
            SYSTEMTIME system_time{};
            if (SUCCEEDED(driver->get_DriverVerDate(&date)) &&
                VariantTimeToSystemTime(date, &system_time)) {
                wchar_t value[32]{};
                swprintf_s(value, _countof(value), L"%02u/%02u/%04u", system_time.wDay, system_time.wMonth,
                           system_time.wYear);
                update.date = value;
            }
            Bstr model, provider;
            driver->get_DriverModel(&model.value);
            driver->get_DriverProvider(&provider.value);
            update.model = model.str();
            update.provider = provider.str();
        }

        out.push_back(std::move(update));
    }
    return S_OK;
}

} // namespace

Result run(const std::vector<Update> &targets, bool desired_hidden, std::atomic_bool &cancel) {
    Result result;
    const HRESULT initialized = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(initialized)) {
        result.status = L"No se pudo inicializar COM: " + hex(initialized);
        return result;
    }

    HRESULT hr = S_OK;
    std::wstring log;
    {
        ComPtr<IUpdateSession> session;
        ComPtr<IUpdateSearcher> searcher;
        hr = CoCreateInstance(__uuidof(UpdateSession), nullptr, CLSCTX_INPROC_SERVER,
                              IID_PPV_ARGS(&session));
        if (SUCCEEDED(hr))
            hr = session->CreateUpdateSearcher(&searcher);

        if (SUCCEEDED(hr) && !targets.empty()) {
            std::vector<Update> changed;
            hr = scan(searcher.Get(), !desired_hidden, changed, targets, true, desired_hidden, log, nullptr);
        }

        if (SUCCEEDED(hr) && !cancel.load(std::memory_order_acquire))
            hr = scan(searcher.Get(), false, result.rows, {}, false, false, log, &cancel);
        if (SUCCEEDED(hr) && !cancel.load(std::memory_order_acquire))
            hr = scan(searcher.Get(), true, result.rows, {}, false, false, log, &cancel);

        if (SUCCEEDED(hr) && !cancel.load(std::memory_order_acquire)) {
            result.valid = true;
            std::size_t verified = 0;
            for (const auto &target : targets) {
                const bool found = std::any_of(result.rows.begin(), result.rows.end(),
                                               [&](const Update &row) {
                                                   return row.id == target.id &&
                                                          row.revision == target.revision &&
                                                          row.hidden == desired_hidden;
                                               });
                verified += found ? 1u : 0u;
            }
            const auto total = targets.size();
            result.status = total
                                ? std::to_wstring(verified) + L" de " + std::to_wstring(total) +
                                      L" actualizaciones verificadas"
                                : std::to_wstring(result.rows.size()) + L" actualizaciones encontradas";
        }
    }

    CoUninitialize();

    if (cancel.load(std::memory_order_acquire)) {
        result.valid = false;
        result.status = L"Búsqueda cancelada";
    } else if (FAILED(hr)) {
        result.valid = false;
        result.status = L"Error de consulta: " + hex(hr);
    }
    if (!log.empty()) {
        if (!result.status.empty())
            result.status += L"\r\n";
        result.status += log;
    }
    return result;
}

} // namespace predator::windows_update::wua
