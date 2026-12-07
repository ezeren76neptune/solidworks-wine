/* Two things Windows does with shared-memory views that Wine does not. The browser engine in the
 * McMaster-Carr add-in (EO.WebEngine) loads its code into its helper process (eowp.exe) through them;
 * the helper quit ("Child process exited unexpectedly") and the task pane stayed blank.
 * 1. OpenFileMapping: FILE_MAP_EXECUTE becomes SECTION_MAP_EXECUTE. Wine passes the flag through as it is
 *    (SECTION_MAP_EXECUTE_EXPLICIT, 0x20), and MapViewOfFile(FILE_MAP_COPY | FILE_MAP_EXECUTE) on that
 *    handle fails with access denied.
 * 2. VirtualProtect: a copy-on-write view accepts PAGE_(EXECUTE_)READWRITE and stays copy-on-write. Wine
 *    refuses it with ERROR_INVALID_PARAMETER, so a failed call is retried as PAGE_(EXECUTE_)WRITECOPY.
 * Injected into a private copy of kernelbase.dll by pe-inject.py, which points the exports here and fills
 * the slots below. Check: tools/tests/mapexec.c. */
typedef void *HANDLE;
typedef unsigned int DWORD;
typedef int BOOL;
typedef unsigned short WCHAR;
typedef unsigned long long SIZE_T;
typedef struct { void *base, *alloc_base; DWORD alloc_protect, pad; SIZE_T size; DWORD state, protect, type, pad2; } MBI;

typedef __attribute__((ms_abi)) HANDLE (*open_t)(DWORD, BOOL, const WCHAR *);
typedef __attribute__((ms_abi)) BOOL (*protect_t)(void *, SIZE_T, DWORD, DWORD *);
typedef __attribute__((ms_abi)) SIZE_T (*query_t)(const void *, MBI *, SIZE_T);

__attribute__((used)) const volatile int slot_OpenFileMappingW = 0x5a5a5a5a;
__attribute__((used)) const volatile int slot_VirtualProtect = 0x5a5a5a5a;
__attribute__((used)) const volatile int slot_VirtualQuery = 0x5a5a5a5a;

#define SLOT(type, name) ((type)((const char *)&slot_##name + slot_##name))
#define FILE_MAP_EXECUTE 0x0020
#define SECTION_MAP_EXECUTE 0x0008
#define PAGE_READWRITE 0x04
#define PAGE_WRITECOPY 0x08
#define PAGE_EXECUTE_READWRITE 0x40
#define PAGE_EXECUTE_WRITECOPY 0x80
#define MEM_MAPPED 0x40000

__attribute__((ms_abi)) HANDLE OpenFileMappingW_wrap(DWORD access, BOOL inherit, const WCHAR *name)
{
    if (access & FILE_MAP_EXECUTE) access = (access & ~FILE_MAP_EXECUTE) | SECTION_MAP_EXECUTE;
    return SLOT(open_t, OpenFileMappingW)(access, inherit, name);
}

__attribute__((ms_abi)) BOOL VirtualProtect_wrap(void *addr, SIZE_T size, DWORD prot, DWORD *old)
{
    protect_t orig = SLOT(protect_t, VirtualProtect);
    MBI info;

    if (orig(addr, size, prot, old)) return 1;
    if (prot != PAGE_READWRITE && prot != PAGE_EXECUTE_READWRITE) return 0;
    if (!SLOT(query_t, VirtualQuery)(addr, &info, sizeof info) || info.type != MEM_MAPPED ||
        !(info.alloc_protect & (PAGE_WRITECOPY | PAGE_EXECUTE_WRITECOPY))) return 0;
    return orig(addr, size, prot == PAGE_READWRITE ? PAGE_WRITECOPY : PAGE_EXECUTE_WRITECOPY, old);
}
