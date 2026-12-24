// Punto de entrada: elige el modo de ejecución.
#include "app/app.hpp"

using namespace app;

// Dispatch only the supported execution modes.
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR, int) {
    try {
        int argc = 0;
        auto args = CommandLineToArgvW(GetCommandLineW(), &argc);
        if (!args)
            return 2;
        std::wstring mode = argc == 2 ? args[1] : L"";
        bool valid = argc == 1 || (argc == 2 && (mode == L"--restore" || mode == L"--restore-unlock" ||
                                                 mode == L"--thermal" || mode == L"--hotkeys"));
        LocalFree(args);
        if (!valid)
            return 2;
        SetProcessDPIAware();
        // Joins every Core thread and cancels subscriptions on all exit paths.
        predator::wmi::ShutdownGuard wmi_core;
        if (mode == L"--hotkeys")
            return hotkeys_host::run(inst);
        if (mode == L"--restore")
            return restore();
        if (mode == L"--restore-unlock")
            return restore_after_unlock();
        if (mode == L"--thermal")
            return thermal_runtime::run(inst);
        INITCOMMONCONTROLSEX icc{sizeof(icc),
                                 ICC_STANDARD_CLASSES | ICC_BAR_CLASSES | ICC_TAB_CLASSES | ICC_UPDOWN_CLASS};
        InitCommonControlsEx(&icc);
        return gui(inst);
    } catch (...) {
        return 2;
    }
}
