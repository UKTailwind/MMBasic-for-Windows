/* The few functions of Windows' DLLs that Windows itself would first look for in the exe's own folder: d2d1, dwmapi, iphlpapi and bcrypt
   are not among its "known DLLs". So they are not linked: each is loaded at its first use, from Windows' system folder and nowhere else.
   A DLL of one of those names beside the exe, in Downloads say, is then never run. The other DLLs of the link line are known ones. */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include "os.h"

void OsDllStart(void) {                         /* first of all: and what Windows' DLLs load themselves (WindowsCodecs.dll by Direct2D) is looked for there only */
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32 | LOAD_LIBRARY_SEARCH_USER_DIRS);
}
static void *From(const WCHAR *dll, const char *name) {
    HMODULE m = LoadLibraryExW(dll, NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    void *f = m ? (void *)GetProcAddress(m, name) : NULL;
    if(!f) OsLog("%ls: no %s, error %lu", dll, name, GetLastError());
    return f;
}
#define FN(dll, ret, name, args, call, none) \
    ret WINAPI name args { static ret (WINAPI *f) args; if(!f) f = (ret (WINAPI *) args)From(dll, #name); return f ? f call : (none); } \
    void *const __imp_##name = (void *)name;

FN(L"d2d1.dll", HRESULT, D2D1CreateFactory, (int type, const void *id, const void *how, void **to), (type, id, how, to), E_FAIL)       /* (with -direct2d) */
FN(L"dwmapi.dll", HRESULT, DwmSetWindowAttribute, (HWND w, DWORD what, const void *v, DWORD n), (w, what, v, n), E_FAIL)
FN(L"bcrypt.dll", LONG, BCryptGenRandom, (void *alg, UCHAR *to, ULONG n, ULONG flags), (alg, to, n, flags), (LONG)0xC0000002)      /* (STATUS_NOT_IMPLEMENTED) */
FN(L"iphlpapi.dll", ULONG, GetAdaptersAddresses, (ULONG family, ULONG flags, void *r, void *to, ULONG *n), (family, flags, r, to, n), ERROR_NOT_SUPPORTED)
FN(L"iphlpapi.dll", DWORD, GetBestInterfaceEx, (void *to, DWORD *index), (to, index), ERROR_NOT_SUPPORTED)
FN(L"iphlpapi.dll", HANDLE, IcmpCreateFile, (void), (), INVALID_HANDLE_VALUE)
FN(L"iphlpapi.dll", BOOL, IcmpCloseHandle, (HANDLE h), (h), FALSE)
FN(L"iphlpapi.dll", DWORD, IcmpSendEcho, (HANDLE h, ULONG to, void *data, WORD n, void *opt, void *ans, DWORD size, DWORD ms), (h, to, data, n, opt, ans, size, ms), 0)
FN(L"iphlpapi.dll", ULONG, ConvertLengthToIpv4Mask, (ULONG n, ULONG *mask), (n, mask), ERROR_NOT_SUPPORTED)
