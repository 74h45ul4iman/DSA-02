// launcher.cpp - the "Start demo.exe" and "Start program.exe" in the zip for another PC. A .bat file cannot
// show an icon, so these tiny programs carry the program icon and start program\TheGodExperiment.exe from
// the folder they sit in. Built twice: with DEMO defined it adds the demo arguments (world 55, day 120).
// Complexity: O(1). Who uses it: tools/launcher/build.bat, for PRESENTATION\TheGodExperiment_Demo.zip only.
#include <windows.h>
#include <string>

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    wchar_t self[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    std::wstring dir(self);
    dir = dir.substr(0, dir.find_last_of(L"\\/"));
    const std::wstring exe = dir + L"\\program\\TheGodExperiment.exe";
#ifdef DEMO
    const wchar_t* args = L"--seed 55 --days 120";
#else
    const wchar_t* args = nullptr;
#endif
    const HINSTANCE r = ShellExecuteW(nullptr, L"open", exe.c_str(), args, (dir + L"\\program").c_str(), SW_SHOWNORMAL);
    if ((INT_PTR)r <= 32) {
        MessageBoxW(nullptr, (L"Could not start\n" + exe + L"\n\nUnzip the whole folder first, and keep the program folder next to this file.").c_str(),
                    L"The God Experiment", MB_OK | MB_ICONERROR);
        return 1;
    }
    return 0;
}
