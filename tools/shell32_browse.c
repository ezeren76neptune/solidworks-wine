/* SHBrowseForFolderW, the older Windows folder picker, shown as KDE's folder dialog.
 * SOLIDWORKS uses it where it asks for a folder outside the Open/Save dialogs (File Locations); Wine's
 * own tree dialog came up there, with no Linux places, and typed Linux paths (/home/...) went into the
 * settings, which Windows programs cannot use. The work is done by SwBrowseForFolderW in swfiledlg.dll
 * (tools/swfiledlg.c); without that DLL, or when it declines, Wine's dialog is shown as before.
 * Injected into a private copy of shell32.dll by pe-inject.py. */
typedef unsigned short WCHAR;
typedef int BOOL;
typedef __attribute__((ms_abi)) void *(*load_t)(const WCHAR *);
typedef __attribute__((ms_abi)) void *(*getproc_t)(void *, const char *);
typedef __attribute__((ms_abi)) BOOL (*sw_browse_t)(void *, void **);
typedef __attribute__((ms_abi)) void *(*browse_t)(void *);

__attribute__((used)) const volatile int slot_SHBrowseForFolderW = 0x5a5a5a5a;
__attribute__((used)) const volatile int symslot___imp_LoadLibraryW = 0x5a5a5a5a;
__attribute__((used)) const volatile int symslot___imp_GetProcAddress = 0x5a5a5a5a;

#define AT(slot) ((const char *)&slot + slot)

__attribute__((ms_abi)) void *SHBrowseForFolderW_wrap(void *info)
{
    static const WCHAR dll[] = u"C:\\windows\\system32\\swfiledlg.dll";
    static const char name[] = "SwBrowseForFolderW";
    void *module = (*(const load_t *)AT(symslot___imp_LoadLibraryW))(dll), *result = 0;
    sw_browse_t browse;

    if (module && (browse = (sw_browse_t)(*(const getproc_t *)AT(symslot___imp_GetProcAddress))(module, name)) &&
        browse(info, &result)) return result;
    return ((browse_t)AT(slot_SHBrowseForFolderW))(info);
}
