/* GetPointerDevice, which Wine's user32 does not export. The browser engine in the McMaster-Carr add-in
 * (EO.WebEngine) resolves its code's imports itself, and with this name missing its helper process quit
 * ("Child process exited unexpectedly"). Wine reports no pointer devices (GetPointerDevices returns none),
 * so no device handle is valid and the answer is always FALSE. Injected into a private copy of user32.dll
 * by pe-inject.py (--export). */
__attribute__((ms_abi)) int GetPointerDevice(void *device, void *info)
{
    return 0;
}
