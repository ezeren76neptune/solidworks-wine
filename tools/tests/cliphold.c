/* cliphold: test for the OpenClipboard wrapper. A second thread opens the clipboard with a window of
   class argv[1] (default __wine_clipboard_manager) and holds it for 500 ms; the main thread tries
   OpenClipboard(NULL) 100 ms in and prints whether and when it succeeded. */
#include <windows.h>
#include <stdio.h>
static const char *cls = "__wine_clipboard_manager";
static HANDLE ready;
static DWORD WINAPI holder(void *arg)
{
    WNDCLASSA wc = {0}; wc.lpfnWndProc = DefWindowProcA; wc.lpszClassName = cls; RegisterClassA(&wc);
    HWND w = CreateWindowA(cls, "", 0, 0, 0, 0, 0, HWND_MESSAGE, 0, 0, 0);
    printf("holder OpenClipboard = %d\n", OpenClipboard(w)); fflush(stdout);
    SetEvent(ready);
    DWORD end = GetTickCount() + 500;
    while (GetTickCount() < end) { MSG m; while (PeekMessageA(&m, 0, 0, 0, PM_REMOVE)) DispatchMessageA(&m); Sleep(5); }
    CloseClipboard();
    printf("holder released at +%lu ms\n", GetTickCount() - (end - 500)); fflush(stdout);
    return 0;
}
int main(int argc, char **argv)
{
    if (argc > 1) cls = argv[1];
    ready = CreateEventA(0, TRUE, FALSE, 0);
    CreateThread(0, 0, holder, 0, 0, 0);
    WaitForSingleObject(ready, INFINITE);
    DWORD t0 = GetTickCount(); Sleep(100);
    BOOL ok = OpenClipboard(NULL);
    printf("main OpenClipboard = %d (err %lu) after %lu ms\n", ok, ok ? 0 : GetLastError(), GetTickCount() - t0);
    if (ok) CloseClipboard();
    Sleep(600);
    return 0;
}
