/* thumbtest: stands in for SOLIDWORKS' document entries with previews (tools/swtaskbar.c). Like tabtest.c, but
   each proxy answers WM_DWMSENDICONICTHUMBNAIL with a solid picture through DwmSetIconicThumbnail: Doc1 green,
   Doc3 magenta, Doc2 never answers (so its preview must be the name card). Run by thumbharness.py.
   Build: x86_64-w64-mingw32-gcc -O2 -s -o thumbtest.exe thumbtest.c -lole32 -luuid -luser32 -lgdi32 -ldwmapi */
#define COBJMACROS
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <shobjidl.h>
#include <dwmapi.h>
#include <stdio.h>
static HWND frame, proxy[3];
static ITaskbarList3 *tb;
static LRESULT CALLBACK proxy_proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_ACTIVATE && LOWORD(w) != WA_INACTIVE)
    {
        WCHAR doc[64], title[96];
        GetWindowTextW(h, doc, 64);
        swprintf(title, 96, L"thumbtest - [%ls]", doc);
        SetWindowTextW(frame, title);
        ITaskbarList3_SetTabActive(tb, h, frame, 0);
        printf("activated %ls\n", doc); fflush(stdout);
        return 0;
    }
    if (m == WM_DWMSENDICONICTHUMBNAIL && h != proxy[1])
    {
        int wd = HIWORD(l), ht = LOWORD(l);
        BITMAPINFO bi = {{ sizeof(bi.bmiHeader), wd, -ht, 1, 32, BI_RGB }};
        DWORD *bits, c = h == proxy[0] ? 0xff00c800 : 0xffdc00dc;
        HBITMAP bm = CreateDIBSection(0, &bi, DIB_RGB_COLORS, (void **)&bits, 0, 0);
        for (int i = 0; i < wd * ht; i++) bits[i] = c;
        HRESULT hr = DwmSetIconicThumbnail(h, bm, 0);
        printf("thumbnail asked %dx%d hr=%lx\n", wd, ht, (unsigned long)hr); fflush(stdout);
        DeleteObject(bm);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static void pump(DWORD ms)
{
    DWORD end = GetTickCount() + ms; MSG msg;
    for (;;)
    {
        while (PeekMessageW(&msg, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
        DWORD now = GetTickCount();
        if ((int)(end - now) <= 0) break;
        MsgWaitForMultipleObjects(0, 0, FALSE, end - now, QS_ALLINPUT);
    }
}
int main(void)
{
    WNDCLASSW wc = {0};
    WCHAR title[64];
    wc.lpfnWndProc = DefWindowProcW; wc.lpszClassName = L"thumbtestFrame";
    wc.hbrBackground = CreateSolidBrush(RGB(20, 60, 160)); RegisterClassW(&wc);
    wc.hbrBackground = 0; wc.lpfnWndProc = proxy_proc; wc.lpszClassName = L"thumbtestThumb"; RegisterClassW(&wc);
    frame = CreateWindowExW(0, L"thumbtestFrame", L"thumbtest - [Doc1.sldprt]", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                            100, 100, 800, 500, 0, 0, 0, 0);
    for (int i = 0; i < 3; i++)
    {
        swprintf(title, 64, L"Doc%d.sldprt", i + 1);
        proxy[i] = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_WINDOWEDGE, L"thumbtestThumb", title,
                                   WS_POPUP | WS_CLIPSIBLINGS | WS_CAPTION | WS_SYSMENU, 0, 0, 0, 0, 0, 0, 0, 0);
    }
    pump(300);
    CoInitialize(NULL);
    if (FAILED(CoCreateInstance(&CLSID_TaskbarList, NULL, CLSCTX_INPROC_SERVER, &IID_ITaskbarList3, (void **)&tb))) return 1;
    ITaskbarList3_HrInit(tb);
    SetForegroundWindow(frame);
    for (int i = 0; i < 3; i++)
    {
        ITaskbarList3_RegisterTab(tb, proxy[i], frame);
        ITaskbarList3_SetTabOrder(tb, proxy[i], NULL);
        SendMessageW(proxy[i], WM_ACTIVATE, WA_ACTIVE, 0);
        pump(300);
    }
    puts("OPENED"); fflush(stdout);
    pump(90000);
    return 0;
}
