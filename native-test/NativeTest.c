#include <windows.h>

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR lpCmdLine, int nCmdShow)
{
    wchar_t msg[1024];
    OSVERSIONINFOW vi;
    SYSTEM_INFO si;
    const wchar_t *proc;
    const wchar_t *mode;

    (void)hInst; (void)hPrev; (void)lpCmdLine; (void)nCmdShow;

    vi.dwOSVersionInfoSize = sizeof(OSVERSIONINFOW);
    GetVersionExW(&vi);
    GetSystemInfo(&si);

    if (si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64) { proc = L"AMD64"; }
    else if (si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_INTEL) { proc = L"x86"; }
    else { proc = L"other"; }

    if (sizeof(void *) == 8) { mode = L"64-bit process"; } else { mode = L"32-bit process"; }

    wsprintfW(msg,
        L"Native OK - no .NET, no runtime, one exe.\n\n"
        L"\u0627\u0644\u0639\u0631\u0628\u064a \u0634\u063a\u0627\u0644: \u062d\u0627\u0636\u0631 / \u063a\u0627\u0626\u0628 / \u0625\u062c\u0627\u0632\u0629 / \u0645\u0623\u0645\u0648\u0631\u064a\u0629\n\n"
        L"Windows %u.%u  build %u\n"
        L"CPU: %s   |   %s",
        (unsigned int)vi.dwMajorVersion,
        (unsigned int)vi.dwMinorVersion,
        (unsigned int)vi.dwBuildNumber,
        proc, mode);

    MessageBoxW(NULL, msg, L"Attendance Test - Native Win32", MB_OK | MB_ICONINFORMATION);
    return 0;
}
