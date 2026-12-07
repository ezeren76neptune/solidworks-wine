/* tokens: list every process of the prefix with its token elevation (full = administrator rights, limited = not).
   Build: x86_64-w64-mingw32-gcc -O2 -s -static-libgcc -o tokens.exe tokens.c -ladvapi32 */
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
int main(void)
{
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W pe = { sizeof(pe) };
    for (BOOL ok = Process32FirstW(snap, &pe); ok; ok = Process32NextW(snap, &pe))
    {
        HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID), t;
        TOKEN_ELEVATION_TYPE type = 0; TOKEN_ELEVATION el = {0}; DWORD n;
        const char *s = "?";
        if (p && OpenProcessToken(p, TOKEN_QUERY, &t))
        {
            GetTokenInformation(t, TokenElevationType, &type, sizeof(type), &n);
            GetTokenInformation(t, TokenElevation, &el, sizeof(el), &n);
            s = type == TokenElevationTypeFull ? "full" : type == TokenElevationTypeLimited ? "limited" : "default";
            CloseHandle(t);
        }
        if (p) CloseHandle(p);
        wprintf(L"%5lu parent %5lu  %-8hs elevated=%lu  %ls\n", pe.th32ProcessID, pe.th32ParentProcessID, s, el.TokenIsElevated, pe.szExeFile);
    }
    return 0;
}
