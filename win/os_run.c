/* os_run.c: other programs run (SYSTEM), the serial ports' names, the environment */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <setupapi.h>
#include <stdio.h>
#include <stdlib.h>
#include "os.h"
struct OsRun { HANDLE p, job, out; };

/* the command as cmd.exe runs it, its words in code page 437; capture: 0 its own business, 1 what it prints, 2 and its errors */
OsRun *OsRunStart(const char *cmd, const char *folder, int capture) {
    char l[1200]; WCHAR w[1200], d[1200], c[MAX_PATH]; HANDLE r = NULL, o = NULL, nul; SECURITY_ATTRIBUTES sa = {sizeof(sa), NULL, TRUE};
    STARTUPINFOW si = {sizeof(si)}; PROCESS_INFORMATION pi; OsRun *q;
    if(!GetEnvironmentVariableW(L"ComSpec", c, MAX_PATH)) lstrcpyW(c, L"cmd.exe");
    snprintf(l, sizeof(l), " /d /s /c \"%s\"", cmd);
    lstrcpyW(w, c); int n = lstrlenW(w); MultiByteToWideChar(437, 0, l, -1, w + n, 1200 - n);
    MultiByteToWideChar(CP_UTF8, 0, folder, -1, d, 1200);
    if(capture && !CreatePipe(&r, &o, &sa, 65536)) return NULL;
    if(r) SetHandleInformation(r, HANDLE_FLAG_INHERIT, 0);
    nul = CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, NULL);
    si.dwFlags = STARTF_USESTDHANDLES; si.hStdInput = nul; si.hStdOutput = o ? o : nul; si.hStdError = capture == 2 ? o : nul;
    BOOL ok = CreateProcessW(c, w, NULL, NULL, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED, NULL, d, &si, &pi);
    if(o) CloseHandle(o);
    CloseHandle(nul);
    if(!ok) { if(r) CloseHandle(r); return NULL; }
    q = calloc(1, sizeof(*q)); q->p = pi.hProcess; q->out = r;
    if(capture) { q->job = CreateJobObjectW(NULL, NULL); AssignProcessToJobObject(q->job, q->p); }
    ResumeThread(pi.hThread); CloseHandle(pi.hThread);
    return q;
}
/* what it has printed: the bytes, 0 none yet, -1 it has finished */
int OsRunRead(OsRun *q, char *b, int n) {
    DWORD there = 0, got; int over = WaitForSingleObject(q->p, 0) == WAIT_OBJECT_0;
    if(q->out && PeekNamedPipe(q->out, NULL, 0, NULL, &there, NULL) && there) {
        if(!ReadFile(q->out, b, there < (DWORD)n ? there : (DWORD)n, &got, NULL)) return -1;
        UINT cp = GetOEMCP();
        if(cp != 437 && cp < 1000) { WCHAR w[4096]; int k = MultiByteToWideChar(cp, 0, b, got > 4096 ? 4096 : got, w, 4096); WideCharToMultiByte(437, 0, w, k, b, n, NULL, NULL); }
        return got;
    }
    return over ? -1 : 0;
}
int OsRunEnd(OsRun *q, int stop) {              /* its exit code; stop: it and all that it started */
    DWORD code = 0;
    if(stop && q->job) TerminateJobObject(q->job, 1);
    GetExitCodeProcess(q->p, &code);
    CloseHandle(q->p); if(q->job) CloseHandle(q->job);
    if(q->out) CloseHandle(q->out);
    free(q);
    return (int)code;
}

/* Linux's name of Wine's port n. Wine numbers them as it finds them when it starts: /dev/ttyS0, 1, ... first (often 32, of which few or none are there), then the USB ones */
static void LinuxName(int n, char *name) {
    static const char *const kind[] = {"ttyS", "ttyUSB", "ttyACM"}; WCHAR w[40]; int k = 0;
    for(int i = 0; i < 3; i++) for(int j = 0; j < 256; j++) {
        swprintf(w, 40, L"\\\\?\\unix\\dev\\%hs%d", kind[i], j);
        if(GetFileAttributesW(w) == INVALID_FILE_ATTRIBUTES && (GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND)) break;
        if(++k == n) { sprintf(name, "/dev/%s%d", kind[i], j); return; }
    }
}
/* the ports in the registry's own list: all of Wine's, whose devices have no names (a user's report, December 2026), and in Windows those of drivers that are not in the
   Ports class. In Wine the name is Linux's, "/dev/ttyUSB0". (One that has been given already is passed over by OsComName.) */
static int ComOther(int k, char *port, char *name) {
    static const WCHAR where[] = L"HARDWARE\\DEVICEMAP\\SERIALCOMM"; WCHAR v[256], w[64]; HKEY key; int found = 0;
    if(RegOpenKeyExW(HKEY_LOCAL_MACHINE, where, 0, KEY_READ, &key)) return 0;
    for(DWORD i = 0; ; i++) {
        DWORD n = 256, m = sizeof(w) - 2, t; memset(w, 0, sizeof(w)); port[0] = name[0] = 0;
        LSTATUS e = RegEnumValueW(key, i, v, &n, NULL, &t, (BYTE *)w, &m);
        if(e == ERROR_MORE_DATA) continue;
        if(e) break;
        if(t == REG_SZ) WideCharToMultiByte(437, 0, w, -1, port, 16, NULL, NULL);
        if(_strnicmp(port, "COM", 3) || k--) continue;
        if(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "wine_get_version")) LinuxName(atoi(port + 3), name);
        found = 1; break;
    }
    RegCloseKey(key);
    return found;
}
/* a serial port and its name in Windows, "COM3" and "USB Serial Device": k from 0; 0 at the end */
static int ComName(int k, char *port, char *name) {
    static const GUID ports = {0x4D36E978, 0xE325, 0x11CE, {0xBF, 0xC1, 0x08, 0x00, 0x2B, 0xE1, 0x03, 0x18}};
    HDEVINFO s = SetupDiGetClassDevsW(&ports, NULL, NULL, DIGCF_PRESENT); SP_DEVINFO_DATA d = {sizeof(d)}; WCHAR w[256]; char *p; int found = 0;
    if(s == INVALID_HANDLE_VALUE) return 0;
    for(DWORD i = 0; SetupDiEnumDeviceInfo(s, i, &d); i++) {
        HKEY key = SetupDiOpenDevRegKey(s, &d, DICS_FLAG_GLOBAL, 0, DIREG_DEV, KEY_READ); DWORD n = sizeof(w) - 2, t;
        port[0] = name[0] = 0; memset(w, 0, sizeof(w));
        if(key != INVALID_HANDLE_VALUE) { if(!RegQueryValueExW(key, L"PortName", NULL, &t, (BYTE *)w, &n)) WideCharToMultiByte(437, 0, w, -1, port, 16, NULL, NULL); RegCloseKey(key); }
        if(_strnicmp(port, "COM", 3) || k--) continue;
        if(SetupDiGetDeviceRegistryPropertyW(s, &d, SPDRP_FRIENDLYNAME, NULL, (BYTE *)w, sizeof(w) - 2, NULL)) WideCharToMultiByte(437, 0, w, -1, name, 200, NULL, NULL);
        if((p = strstr(name, " (COM")) != NULL) *p = 0;
        found = 1; break;
    }
    SetupDiDestroyDeviceInfoList(s);
    return found || ComOther(k, port, name);
}
int OsComName(int k, char *port, char *name) {              /* (by their numbers) */
    char p[20], q[256]; int was = 0;
    for(;; k--) {
        int best = 1 << 30, at = -1;
        for(int i = 0; ComName(i, p, q); i++) { int n = atoi(p + 3); if(n > was && n < best) { best = n; at = i; } }
        if(at < 0) return 0;
        if(!k) return ComName(at, port, name);
        was = best;
    }
}
int OsEnv(const char *name, char *b, int n) {
    WCHAR w[256], v[4096]; b[0] = 0;
    MultiByteToWideChar(437, 0, name, -1, w, 256);
    DWORD k = GetEnvironmentVariableW(w, v, 4096);
    if(!k || k >= 4096) return 0;
    if(!WideCharToMultiByte(437, 0, v, -1, b, n, NULL, NULL)) b[n - 1] = 0;     /* (longer: cut) */
    return 1;
}
int64_t OsCounter(void) { LARGE_INTEGER n; QueryPerformanceCounter(&n); return n.QuadPart; }
int64_t OsCounterRate(void) { LARGE_INTEGER n; QueryPerformanceFrequency(&n); return n.QuadPart; }

/* the program named when MMBasic was started: its whole Windows path, in UTF-8, and what follows it; NULL: none */
const char *OsStartFile(const char **args) {
    static const char *const valued[] = {"port", "home", "flash", "log", "wav", "testg2", "testpad", "testfault", "monitor", "large", NULL};
    static char path[1200], rest[1200]; WCHAR w[1200], f[1200];
    for(int i = 1; i < OsArgc; i++) {
        if(OsArgv[i][0] == '-') {
            for(int k = 0; valued[k]; k++) if(!_stricmp(OsArgv[i] + 1, valued[k]) && i + 1 < OsArgc && OsArgv[i + 1][0] != '-' && ((strcmp(valued[k], "large") && strcmp(valued[k], "testg2")) || OsArgv[i + 1][0] <= '9')) { i++; break; }
            continue;
        }
        MultiByteToWideChar(CP_UTF8, 0, OsArgv[i], -1, w, 1200);
        if(!GetFullPathNameW(w, 1200, f, NULL)) return NULL;
        WideCharToMultiByte(CP_UTF8, 0, f, -1, path, sizeof(path), NULL, NULL);
        rest[0] = 0;
        while(++i < OsArgc) if(strlen(rest) + strlen(OsArgv[i]) < sizeof(rest) - 2) { if(*rest) strcat(rest, " "); strcat(rest, OsArgv[i]); }
        *args = rest;
        return path;
    }
    return NULL;
}
