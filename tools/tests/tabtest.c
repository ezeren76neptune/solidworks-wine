/* tabtest: stands in for SOLIDWORKS' per-document taskbar entries (tools/swtaskbar.c).
   Like SOLIDWORKS, it creates a frame window plus one hidden proxy window per "document"
   (WS_POPUP|WS_CAPTION, WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE, titled with the file name) and hands
   each proxy to ITaskbarList3::RegisterTab. A proxy's WM_ACTIVATE switches the frame's title to
   that document and calls SetTabActive, as SOLIDWORKS does; each document is activated when it is
   "opened", so the last one starts active.
   Checks (PASS/FAIL lines, exit code = failures): after RegisterTab the inactive documents' proxies
   are shown minimized, the active one is hidden (the frame's own entry stands for it) and the frame
   is untouched; WM_SYSCOMMAND SC_RESTORE (what Wine sends when the window manager restores the
   proxy, i.e. the user picked its taskbar entry) switches the document, hides that proxy and gives
   the previously active one its minimized entry back; the frame's title reads as set through
   GetWindowText but is stored document-first ("Doc2.sldprt - tabtest", what X11 shows). Like
   SOLIDWORKS' frame, the frame builds its title itself: WM_SETTEXT gets the document name and the
   frame stores "tabtest - [<name>]". After
   UnregisterTab every proxy is hidden.
   tabtest.exe [seconds]: then keeps running that long, so the taskbar can be tried by hand.
   The SC_RESTORE check here is sent in-process and cannot catch problems in the round trip with the
   window manager (the proxy restore loop of the first swtaskbar build passed it). The regression
   test for that is taskbar-harness.sh next to this file: it runs this program under a headless
   KWin and picks the entries the way the taskbar does.
   Build: x86_64-w64-mingw32-gcc -O2 -o tabtest.exe tabtest.c -lole32 -luuid -luser32
   Run in a scratch prefix: WINEPREFIX=/tmp/pfx bin/sw-wine wine tabtest.exe */
#define COBJMACROS
#include <windows.h>
#include <shobjidl.h>
#include <stdio.h>
#define N 3
static HWND frame, proxy[N];
static ITaskbarList3 *tb;
static int fails;
static void check(int ok, const char *what, int i)
{
    printf("%s %s %d\n", ok ? "PASS" : "FAIL", what, i);
    fflush(stdout);
    if (!ok) fails++;
}
static LRESULT CALLBACK proxy_proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_ACTIVATE && LOWORD(w) != WA_INACTIVE)
    {
        WCHAR doc[64];
        GetWindowTextW(h, doc, 64);
        SetWindowTextW(frame, doc);     /* the frame makes "tabtest - [doc]" of it */
        ITaskbarList3_SetTabActive(tb, h, frame, 0);
        printf("activated %ls\n", doc);
        fflush(stdout);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
/* like SOLIDWORKS' frame: handed a document name, it stores "tabtest - [name]" */
static LRESULT CALLBACK frame_proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_SETTEXT && l && wcsncmp((const WCHAR *)l, L"tabtest", 7))
    {
        WCHAR title[96];
        swprintf(title, 96, L"tabtest - [%ls]", (const WCHAR *)l);
        return DefWindowProcW(h, m, w, (LPARAM)title);
    }
    return DefWindowProcW(h, m, w, l);
}
static void pump(DWORD ms)
{
    DWORD end = GetTickCount() + ms;
    MSG msg;
    for (;;)
    {
        while (PeekMessageW(&msg, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
        DWORD now = GetTickCount();
        if ((int)(end - now) <= 0) break;
        MsgWaitForMultipleObjects(0, 0, FALSE, end - now, QS_ALLINPUT);
    }
}
int main(int argc, char **argv)
{
    WNDCLASSW wc = { 0 };
    WCHAR title[64];

    wc.lpfnWndProc = frame_proc; wc.lpszClassName = L"tabtestFrame"; wc.hCursor = LoadCursorW(0, (LPCWSTR)IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); RegisterClassW(&wc);
    wc.lpfnWndProc = proxy_proc; wc.lpszClassName = L"tabtestThumb"; RegisterClassW(&wc);
    frame = CreateWindowExW(0, L"tabtestFrame", L"tabtest - [Doc1.sldprt]", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                            100, 100, 640, 400, 0, 0, 0, 0);
    for (int i = 0; i < N; i++)
    {
        swprintf(title, 64, L"Doc%d.sldprt", i + 1);
        proxy[i] = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_WINDOWEDGE, L"tabtestThumb", title,
                                   WS_POPUP | WS_CLIPSIBLINGS | WS_CAPTION | WS_SYSMENU, 0, 0, 0, 0, 0, 0, 0, 0);
    }
    pump(300);
    CoInitialize(NULL);
    if (FAILED(CoCreateInstance(&CLSID_TaskbarList, NULL, CLSCTX_INPROC_SERVER, &IID_ITaskbarList3, (void **)&tb)))
    {
        puts("FAIL no TaskbarList");
        return 1;
    }
    ITaskbarList3_HrInit(tb);
    for (int i = 0; i < N; i++)
    {
        check(ITaskbarList3_RegisterTab(tb, proxy[i], frame) == S_OK, "RegisterTab", i);
        ITaskbarList3_SetTabOrder(tb, proxy[i], NULL);
        SendMessageW(proxy[i], WM_ACTIVATE, WA_ACTIVE, 0);     /* opening a document makes it active */
    }
    pump(3000);     /* entries settle asynchronously: each draws its preview, then is minimized */
    for (int i = 0; i < N - 1; i++)
        check(IsWindowVisible(proxy[i]) && IsIconic(proxy[i]), "inactive proxy shown minimized", i);
    check(!IsWindowVisible(proxy[N - 1]), "active proxy hidden", N - 1);
    check(IsWindowVisible(frame) && !IsIconic(frame), "frame untouched", 0);

    /* what Wine does when the window manager restores the proxy */
    SendMessageW(proxy[1], WM_SYSCOMMAND, SC_RESTORE, 0);
    pump(3000);
    GetWindowTextW(frame, title, 64);
    check(!wcscmp(title, L"tabtest - [Doc2.sldprt]"), "SC_RESTORE switches document (GetWindowText unchanged)", 1);
    InternalGetWindowText(frame, title, 64);
    check(!wcscmp(title, L"Doc2.sldprt - tabtest"), "stored title starts with the document", 1);
    check(!IsWindowVisible(proxy[1]), "picked proxy hidden (now active)", 1);
    check(IsWindowVisible(proxy[N - 1]) && IsIconic(proxy[N - 1]), "previously active proxy minimized again", N - 1);

    if (argc > 1)
    {
        printf("running %s s: pick the Doc entries under the taskbar button\n", argv[1]);
        fflush(stdout);
        pump(atoi(argv[1]) * 1000);
    }
    for (int i = 0; i < N; i++) ITaskbarList3_UnregisterTab(tb, proxy[i]);
    pump(300);
    for (int i = 0; i < N; i++) check(!IsWindowVisible(proxy[i]), "UnregisterTab hides proxy", i);
    ITaskbarList3_Release(tb);
    printf("%d failures\n", fails);
    return fails;
}
