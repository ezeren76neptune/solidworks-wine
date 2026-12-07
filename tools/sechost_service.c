/* Windows services run with administrator rights (as LocalSystem); under Wine they inherited the limited
 * token every process gets, so a service could not do admin work for the user. The 3DEXPERIENCE Launcher
 * service runs the SOLIDWORKS for Makers uninstaller and installer for an update; the uninstaller refused
 * ("must be run from an elevated Command Prompt") and the update failed with "Uninstallation Error".
 * A process becomes a service when it calls StartServiceCtrlDispatcher, so these wrappers first give the
 * process Wine's admin token (ProcessWineGrantAdminToken, as Wine does for explorer.exe); the programs
 * the service starts afterwards inherit it. Injected into a private copy of sechost.dll by pe-inject.py,
 * which points the exports here and fills the slots below. Check: tools/tests/tokens.exe. */
typedef void *HANDLE;
typedef int BOOL;
typedef long NTSTATUS;
typedef __attribute__((ms_abi)) NTSTATUS (*set_info_t)(HANDLE, int, void *, unsigned int);
typedef __attribute__((ms_abi)) BOOL (*dispatcher_t)(const void *);

__attribute__((used)) const volatile int slot_StartServiceCtrlDispatcherW = 0x5a5a5a5a;
__attribute__((used)) const volatile int slot_StartServiceCtrlDispatcherA = 0x5a5a5a5a;
__attribute__((used)) const volatile int symslot___imp_NtSetInformationProcess = 0x5a5a5a5a;

#define AT(slot) ((const char *)&slot + slot)
#define ProcessWineGrantAdminToken 1002

static void grant_admin(void)
{
    (*(const set_info_t *)AT(symslot___imp_NtSetInformationProcess))((HANDLE)-1, ProcessWineGrantAdminToken, 0, 0);
}

__attribute__((ms_abi)) BOOL StartServiceCtrlDispatcherW_wrap(const void *table)
{
    grant_admin();
    return ((dispatcher_t)AT(slot_StartServiceCtrlDispatcherW))(table);
}

__attribute__((ms_abi)) BOOL StartServiceCtrlDispatcherA_wrap(const void *table)
{
    grant_admin();
    return ((dispatcher_t)AT(slot_StartServiceCtrlDispatcherA))(table);
}
