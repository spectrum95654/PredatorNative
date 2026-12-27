#include "setup/internal.hpp"

namespace setup_app {
}
using namespace setup_app;


int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR, int) {
    try {
        SetProcessDPIAware();
        INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_STANDARD_CLASSES};
        InitCommonControlsEx(&icc);
        check(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED), "COM");

        struct C {
            ~C() {
                CoUninitialize();
            }
        } com;

        verify_owner();
        int argc{};
        auto argv = CommandLineToArgvW(GetCommandLineW(), &argc);
        win(argv != nullptr, "Argumentos");
        std::wstring mode = argc > 1 ? argv[1] : L"";
        DWORD parent = argc == 3 ? wcstoul(argv[2], nullptr, 10) : 0;
        LocalFree(argv);
        if (mode == L"--uninstall" && argc == 2) {
            GUID g{};
            check(CoCreateGuid(&g), "Identificador temporal");
            wchar_t guid[40]{};
            win(StringFromGUID2(g, guid, 40) > 0, "Identificador temporal");
            auto tmp =
                fs::path(known(FOLDERID_ProgramFiles)) / (std::wstring(L"PredatorNative.Uninstall-") + guid);
            win(fs::create_directory(tmp), "Crear temporal protegido");
            auto copy = tmp / setupname;
            fs::copy_file(self(), copy);
            auto args = L"--uninstall-copy " + std::to_wstring(GetCurrentProcessId());
            SHELLEXECUTEINFOW si{};
            si.cbSize = sizeof(si);
            si.lpFile = copy.c_str();
            si.lpParameters = args.c_str();
            si.nShow = SW_SHOWNORMAL;
            win(ShellExecuteExW(&si) != FALSE, "Abrir desinstalador");
            return 0;
        }
        if (mode == L"--uninstall-copy" && argc == 3 && parent) {
            auto p = self();
            win(p.parent_path().parent_path() == fs::path(known(FOLDERID_ProgramFiles)) &&
                    p.parent_path().filename().wstring().rfind(L"PredatorNative.Uninstall-", 0) == 0,
                "Ruta desinstalador temporal");
            Handle previous{OpenProcess(SYNCHRONIZE, FALSE, parent)};
            if (previous.h)
                win(WaitForSingleObject(previous.h, 10000) == WAIT_OBJECT_0, "Cerrar instalador anterior");
            removing = true;
        } else
            win(argc == 1, "Argumentos invalidos");
        Handle gate{CreateMutexW(nullptr, FALSE, L"Global\\PredatorNative.Setup")};
        auto last = GetLastError();
        win(gate.h && last != ERROR_ALREADY_EXISTS, "Otra instalacion en curso");
        display_path = dest().wstring();
        if (!removing && !owner().empty()) {
            defaults[0] = task_enabled(true);
        }
        WNDCLASSW wc{};
        wc.hInstance = inst;
        wc.lpfnWndProc = proc;
        wc.lpszClassName = L"PredatorNative.Setup";
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(101));
        wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
        win(RegisterClassW(&wc) != 0, "Ventana instalador");
        // Siempre centrado en el área de trabajo del monitor donde está el cursor.
        const int width = MulDiv(720, GetDpiForSystem(), 96), height = MulDiv(466, GetDpiForSystem(), 96);
        POINT cursor{};
        GetCursorPos(&cursor);
        MONITORINFO monitor{};
        monitor.cbSize = sizeof(monitor);
        win(GetMonitorInfoW(MonitorFromPoint(cursor, MONITOR_DEFAULTTOPRIMARY), &monitor) != FALSE,
            "Información del monitor");
        const RECT &work = monitor.rcWork;
        const int left = work.left + (work.right - work.left - width) / 2;
        const int top = work.top + (work.bottom - work.top - height) / 2;
        auto h = CreateWindowW(wc.lpszClassName,
                               removing ? L"Desinstalar PredatorNative" : L"Instalar PredatorNative",
                               WS_POPUP | WS_BORDER | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN,
                               left, top, width, height, nullptr, nullptr, inst, nullptr);
        if (!h && owns_font) {
            DeleteObject(font);
            font = nullptr;
            owns_font = false;
        }
        win(h != nullptr, "Crear ventana");
        gdi_engine::apply_window_frame(h, false);
        ShowWindow(h, SW_SHOW);
        MSG msg{};
        for (;;) {
            HANDLE handle = operation.joinable() ? operation.native_handle() : nullptr;
            DWORD count = handle ? 1u : 0u;
            auto wait = MsgWaitForMultipleObjectsEx(count, handle ? &handle : nullptr, INFINITE, QS_ALLINPUT,
                                                    MWMO_INPUTAVAILABLE);
            if (count && wait == WAIT_OBJECT_0) {
                operation.join();
                MSG stage_msg{};
                while (PeekMessageW(&stage_msg, h, stage_message, stage_message, PM_REMOVE))
                    DispatchMessageW(&stage_msg);
                if (operation_ok) {
                    SendMessageW(progress, PBM_SETPOS, 100, 0);
                    log(gdi_engine::LogSeverity::Success,
                        operation_remove ? L"Desinstalación completada. Las preferencias se conservan."
                                         : L"Instalación / actualización completada.");
                    result = 0;
                } else {
                    log(gdi_engine::LogSeverity::Error, error_text(operation_error.c_str()).c_str());
                }
                enabled(h, true);
                if (removing && operation_ok)
                    EnableWindow(remove_button, FALSE);
                continue;
            }
            if (wait != WAIT_OBJECT_0 + count) {
                if (operation.joinable())
                    operation.join();
                break;
            }
            if (!PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
                continue;
            if (msg.message == WM_QUIT) {
                if (operation.joinable())
                    operation.join();
                break;
            }
            if (!IsDialogMessageW(h, &msg)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
        if (header_icon)
            DestroyIcon(header_icon);
        if (owns_font) {
            DeleteObject(font);
            font = nullptr;
            owns_font = false;
        }
        if (removing) {
            auto p = self();
            if (p.parent_path().parent_path() == fs::path(known(FOLDERID_ProgramFiles)) &&
                p.parent_path().filename().wstring().rfind(L"PredatorNative.Uninstall-", 0) == 0) {
                MoveFileExW(p.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
                MoveFileExW(p.parent_path().c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
            }
        }
        return result;
    } catch (const std::exception &e) {
        error(nullptr, e.what());
        return 2;
    }
}
