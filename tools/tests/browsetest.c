/* browsetest: check for SHBrowseForFolderW (tools/shell32_browse.c). Asks for a folder, starting at
 * C:\windows through the callback, and prints what came back.
 * Build: x86_64-w64-mingw32-gcc -O2 -Wall -s -static-libgcc -municode -o browsetest.exe browsetest.c -lshell32 -lole32 */
#include <windows.h>
#include <shlobj.h>
#include <stdio.h>
static int CALLBACK cb(HWND h, UINT msg, LPARAM l, LPARAM data)
{
    if (msg == BFFM_INITIALIZED) SendMessageW(h, BFFM_SETSELECTIONW, TRUE, data);
    return 0;
}
int wmain(void)
{
    WCHAR name[MAX_PATH] = L"", path[MAX_PATH] = L"";
    BROWSEINFOW bi = {0};
    OleInitialize(NULL);
    bi.pszDisplayName = name; bi.lpszTitle = L"Add a folder"; bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    bi.lpfn = cb; bi.lParam = (LPARAM)L"C:\\windows";
    LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
    if (pidl && SHGetPathFromIDListW(pidl, path)) wprintf(L"PICKED path=%ls name=%ls\n", path, name);
    else wprintf(L"CANCELLED\n");
    return 0;
}
