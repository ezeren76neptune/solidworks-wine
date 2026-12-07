/* openparent: run twice. Without arguments it launches itself as a child ("child"); the child finds its parent
   (NtQueryInformationProcess ProcessBasicInformation), then tries OpenProcess(parent) with each access right, and
   DebugActiveProcess, and prints which fail with what error. Reproduces eowp.exe's "Can't attach process ...: error 5". */
#include <windows.h>
#include <stdio.h>
typedef LONG (WINAPI *qip_t)(HANDLE, ULONG, void *, ULONG, ULONG *);
struct pbi { void *exit; void *peb; ULONG_PTR affinity; LONG prio; ULONG_PTR pid; ULONG_PTR ppid; };
static void tryopen(DWORD pid, DWORD access, const char *name)
{
    HANDLE h = OpenProcess(access, FALSE, pid);
    printf("  OpenProcess(parent %#lx, %-34s %#010lx) = %s", pid, name, access, h ? "ok" : "FAILED");
    if (!h) printf(" error %lu", GetLastError());
    printf("\n"); fflush(stdout);
    if (h) CloseHandle(h);
}
int main(int argc, char **argv)
{
    if (argc == 1) {
        char cmd[MAX_PATH + 16]; GetModuleFileNameA(NULL, cmd, MAX_PATH); strcat(cmd, " child");
        STARTUPINFOA si = { sizeof si }; PROCESS_INFORMATION pi;
        printf("parent pid %#lx\n", GetCurrentProcessId()); fflush(stdout);
        if (!CreateProcessA(NULL, cmd, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) { printf("CreateProcess failed\n"); return 1; }
        WaitForSingleObject(pi.hProcess, 20000);
        return 0;
    }
    struct pbi b = {0}; qip_t q = (qip_t)GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQueryInformationProcess");
    LONG st = q(GetCurrentProcess(), 0, &b, sizeof b, NULL);
    printf("child pid %#lx, NtQueryInformationProcess = %#lx, parent pid from PBI = %#llx\n", GetCurrentProcessId(), (unsigned long)st, (unsigned long long)b.ppid);
    DWORD pp = (DWORD)b.ppid;
    tryopen(pp, PROCESS_QUERY_LIMITED_INFORMATION, "QUERY_LIMITED_INFORMATION");
    tryopen(pp, PROCESS_QUERY_INFORMATION, "QUERY_INFORMATION");
    tryopen(pp, SYNCHRONIZE, "SYNCHRONIZE");
    tryopen(pp, PROCESS_VM_READ, "VM_READ");
    tryopen(pp, PROCESS_VM_WRITE | PROCESS_VM_OPERATION, "VM_WRITE|VM_OPERATION");
    tryopen(pp, PROCESS_DUP_HANDLE, "DUP_HANDLE");
    tryopen(pp, PROCESS_CREATE_THREAD, "CREATE_THREAD");
    tryopen(pp, PROCESS_TERMINATE, "TERMINATE");
    tryopen(pp, PROCESS_SUSPEND_RESUME, "SUSPEND_RESUME");
    tryopen(pp, PROCESS_ALL_ACCESS, "ALL_ACCESS");
    BOOL ok = DebugActiveProcess(pp);
    printf("  DebugActiveProcess(parent) = %s", ok ? "ok" : "FAILED"); if (!ok) printf(" error %lu", GetLastError()); printf("\n");
    if (ok) DebugActiveProcessStop(pp);
    return 0;
}
