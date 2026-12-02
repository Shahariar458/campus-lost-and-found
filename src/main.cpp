#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <commctrl.h>
#include <objidl.h>
#include <gdiplus.h>

#include <filesystem>
#include <string>

#include "backend/LostFoundSystem.h"
#include "ui/MainWindow.h"

namespace {

std::string resolveDataFilePath() {
    std::error_code ec;
    if (std::filesystem::exists("data/reports.csv", ec)) {
        return "data/reports.csv";
    }
    
    wchar_t exePath[MAX_PATH]{};
    const DWORD len = GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    if (len > 0 && len < MAX_PATH) {
        std::filesystem::path exeDir = std::filesystem::path(exePath).parent_path();
        return (exeDir / "data" / "reports.csv").string();
    }
    return "data/reports.csv";
}

}  // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    // Enable DPI awareness and modern Windows Common Controls.
    SetProcessDPIAware();

    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES;
    InitCommonControlsEx(&icc);

    Gdiplus::GdiplusStartupInput gdiplusStartupInput;
    ULONG_PTR gdiplusToken = 0;
    if (Gdiplus::GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, nullptr) != Gdiplus::Ok) {
        MessageBoxW(nullptr, L"Failed to initialize Windows GDI+.", L"CampusFind Error", MB_ICONERROR);
        return 1;
    }

    int exitCode = 0;
    {
        CampusLostFound::LostFoundSystem system(resolveDataFilePath());
        system.loadData();

        CampusLostFound::UI::MainWindow mainWindow(system);
        if (!mainWindow.create(hInstance, nCmdShow)) {
            MessageBoxW(nullptr, L"Failed to create CampusFind main window.", L"CampusFind Error", MB_ICONERROR);
            Gdiplus::GdiplusShutdown(gdiplusToken);
            return 1;
        }

        exitCode = mainWindow.runMessageLoop();
        system.saveData();
    }

    Gdiplus::GdiplusShutdown(gdiplusToken);
    return exitCode;
}
