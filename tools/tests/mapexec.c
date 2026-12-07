/* mapexec: check for tools/kernelbase_mapping.c. A section opened with FILE_MAP_EXECUTE must be mappable
 * as an executable copy-on-write view, and that view must accept PAGE_READWRITE, as on Windows. Exit code 0 and "PASS" when it is.
 * Build: x86_64-w64-mingw32-gcc -O2 -Wall -s -static-libgcc -o mapexec.exe mapexec.c */
#include <windows.h>
#include <stdio.h>
int main(void)
{
    HANDLE m = CreateFileMappingW(INVALID_HANDLE_VALUE, NULL, PAGE_EXECUTE_READWRITE, 0, 0x30000, L"mapexec.self");
    HANDLE h = m ? OpenFileMappingW(FILE_MAP_WRITE | FILE_MAP_READ | FILE_MAP_EXECUTE, FALSE, L"mapexec.self") : NULL;
    void *p = h ? MapViewOfFile(h, FILE_MAP_COPY | FILE_MAP_EXECUTE, 0, 0, 0x21000) : NULL;
    DWORD error = p ? 0 : GetLastError();
    /* a plain open must still not allow execution */
    HANDLE r = OpenFileMappingW(FILE_MAP_READ, FALSE, L"mapexec.self");
    void *q = r ? MapViewOfFile(r, FILE_MAP_READ | FILE_MAP_EXECUTE, 0, 0, 0x1000) : NULL;
    printf("execute view after FILE_MAP_EXECUTE open: %s (error %lu)\n", p ? "ok" : "FAILED", error);
    printf("execute view after read-only open:        %s\n", q ? "ALLOWED" : "refused");
    /* a copy-on-write view must accept PAGE_READWRITE, and the write must stay private */
    DWORD old;
    BOOL vp = p && VirtualProtect(p, 0x1000, PAGE_READWRITE, &old);
    DWORD vperr = vp ? 0 : GetLastError();
    const char *shared = vp ? MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0x1000) : NULL;
    if (vp) *(volatile char *)p = 1;
    BOOL priv = shared && shared[0] == 0;
    printf("PAGE_READWRITE on copy-on-write view:      %s (error %lu), write stays private: %s\n",
           vp ? "ok" : "FAILED", vperr, priv ? "yes" : "no");
    printf("%s\n", p && !q && priv ? "PASS" : "FAIL");
    return p && !q && priv ? 0 : 1;
}
