/* OpenClipboard that waits while Wine's own clipboard bridge has the clipboard open.
 * Wine's X11 driver runs a clipboard manager (window class __wine_clipboard_manager, in explorer.exe)
 * that opens the Windows clipboard whenever it hands a change over to the desktop, or renders data a
 * Linux program (such as Plasma's clipboard history) asks for. Windows has nothing like it, and
 * programs that write the clipboard twice in a row get a failed OpenClipboard while it is busy:
 * SOLIDWORKS places a component from the Insert Component "Open documents" list through
 * COleDataSource::SetClipboard, whose OleSetClipboard does not retry, so the open failed with
 * CLIPBRD_E_CANT_OPEN and SOLIDWORKS showed an empty error box.
 * When the open fails and the clipboard is held by that manager window, this waits for it (up to
 * 2 s), dispatching sent messages meanwhile, since the manager may be waiting for this very thread
 * to render a delayed-rendered format (WM_RENDERFORMAT). Any other holder fails at once, as on
 * Windows. Injected into a private copy of user32.dll by pe-inject.py, which points the export here
 * and fills the slots below. */
typedef void *HANDLE;
typedef unsigned int DWORD, UINT;
typedef int BOOL;
typedef unsigned short WCHAR;
typedef struct { HANDLE hwnd; UINT message; unsigned long long wParam; long long lParam; DWORD time; int pt[2]; DWORD priv; } MSG;

typedef __attribute__((ms_abi)) BOOL (*open_t)(HANDLE);
typedef __attribute__((ms_abi)) HANDLE (*get_open_t)(void);
typedef __attribute__((ms_abi)) int (*class_name_t)(HANDLE, WCHAR *, int);
typedef __attribute__((ms_abi)) DWORD (*msgwait_t)(DWORD, const HANDLE *, BOOL, DWORD, DWORD);
typedef __attribute__((ms_abi)) BOOL (*peek_t)(MSG *, HANDLE, UINT, UINT, UINT);

__attribute__((used)) const volatile int slot_OpenClipboard = 0x5a5a5a5a;
__attribute__((used)) const volatile int slot_GetOpenClipboardWindow = 0x5a5a5a5a;
__attribute__((used)) const volatile int slot_GetClassNameW = 0x5a5a5a5a;
__attribute__((used)) const volatile int slot_MsgWaitForMultipleObjects = 0x5a5a5a5a;
__attribute__((used)) const volatile int slot_PeekMessageW = 0x5a5a5a5a;

#define SLOT(type, name) ((type)((const char *)&slot_##name + slot_##name))
#define QS_SENDMESSAGE 0x0040
#define PM_NOREMOVE 0x0000
#define PM_QS_SENDMESSAGE (QS_SENDMESSAGE << 16)

static BOOL held_by_wine_bridge(void)
{
    static const char name[] = "__wine_clipboard_manager";
    WCHAR cls[32];
    HANDLE w = SLOT(get_open_t, GetOpenClipboardWindow)();
    int n;

    if (!w || (n = SLOT(class_name_t, GetClassNameW)(w, cls, 32)) != (int)sizeof(name) - 1) return 0;
    for (int i = 0; i < n; i++) if (cls[i] != (WCHAR)name[i]) return 0;
    return 1;
}

__attribute__((ms_abi)) BOOL OpenClipboard_wrap(HANDLE hwnd)
{
    open_t orig = SLOT(open_t, OpenClipboard);
    MSG msg;

    for (int i = 0; i < 200; i++)             /* 200 x 10 ms */
    {
        if (orig(hwnd)) return 1;
        if (!held_by_wine_bridge()) return 0;
        /* wait 10 ms, waking for sent messages, and let them through */
        SLOT(msgwait_t, MsgWaitForMultipleObjects)(0, 0, 0, 10, QS_SENDMESSAGE);
        SLOT(peek_t, PeekMessageW)(&msg, 0, 0, 0, PM_NOREMOVE | PM_QS_SENDMESSAGE);
    }
    return orig(hwnd);
}
