/* wglChoosePixelFormatARB that drops the accumulation-buffer and swap-method wishes when
 * nothing matches them. On an NVIDIA GPU SOLIDWORKS asks for its graphics view's pixel format
 * with WGL_ACCUM_BITS_ARB 32 (+ 8 bits per channel) and WGL_SWAP_METHOD_ARB = copy. NVIDIA's
 * GLX has no window config with depth 24, stencil 8 and an accumulation buffer, so Wine found
 * no format, SOLIDWORKS never created the view's context, and the 3D view stayed black.
 * When the original call succeeds with zero formats, it is retried once without those
 * attributes; a call that already finds formats is not changed.
 * shortcut: a format without an accumulation buffer is returned to a caller that asked for one;
 * upgrade if SOLIDWORKS turns out to draw with glAccum (nothing seen so far).
 * The function is reached through wglGetProcAddress, which is wrapped to hand this out.
 * Injected into a private copy of opengl32.dll by pe-inject.py. */
typedef void *HANDLE;
typedef unsigned int UINT;
typedef int BOOL;

typedef __attribute__((ms_abi)) void *(*getproc_t)(const char *);
typedef __attribute__((ms_abi)) BOOL (*choose_t)(HANDLE, const int *, const float *, UINT, int *, UINT *);

__attribute__((used)) const volatile int slot_wglGetProcAddress = 0x5a5a5a5a;
__attribute__((used)) const volatile int symslot_wglChoosePixelFormatARB = 0x5a5a5a5a;

#define SLOT(type, name) ((type)((const char *)&slot_##name + slot_##name))
#define SYMSLOT(type, name) ((type)((const char *)&symslot_##name + symslot_##name))
#define WGL_SWAP_METHOD_ARB 0x2007
#define WGL_ACCUM_BITS_ARB 0x201d
#define WGL_ACCUM_ALPHA_BITS_ARB 0x2021
#define MAX_PAIRS 64

__attribute__((ms_abi)) BOOL ChoosePixelFormatARB_wrap(HANDLE hdc, const int *ai, const float *af, UINT max,
                                                       int *formats, UINT *num)
{
    choose_t orig = SYMSLOT(choose_t, wglChoosePixelFormatARB);
    int copy[2 * MAX_PAIRS + 2];
    UINT i, n = 0, dropped = 0;
    BOOL ret = orig(hdc, ai, af, max, formats, num);

    if (!ret || !num || *num || !ai) return ret;
    for (i = 0; ai[i]; i += 2)
    {
        if (i >= 2 * MAX_PAIRS) return ret;
        if (ai[i] == WGL_SWAP_METHOD_ARB || (ai[i] >= WGL_ACCUM_BITS_ARB && ai[i] <= WGL_ACCUM_ALPHA_BITS_ARB))
        {
            dropped++;
            continue;
        }
        copy[n++] = ai[i];
        copy[n++] = ai[i + 1];
    }
    if (!dropped) return ret;
    copy[n] = 0;
    copy[n + 1] = 0;
    return orig(hdc, copy, af, max, formats, num);
}

__attribute__((ms_abi)) void *wglGetProcAddress_wrap(const char *name)
{
    static const char want[] = "wglChoosePixelFormatARB";
    void *p = SLOT(getproc_t, wglGetProcAddress)(name);
    UINT i;

    if (!p || !name) return p;
    for (i = 0; want[i] && name[i] == want[i]; i++) ;
    if (want[i] || name[i]) return p;
    return (void *)ChoosePixelFormatARB_wrap;
}
