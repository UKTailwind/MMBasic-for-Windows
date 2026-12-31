/* The game controllers, for pad.c. Xbox ones come by XInput, which is part of Windows; any other as its own HID reports,
   by raw input, so that the CMM2's own code reads them as it does from USB. The window's thread takes the raw input, a
   thread here polls XInput, and pad.c takes what they put in the queue. */
#define UNICODE
#define _UNICODE
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <xinput.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
extern "C" {
#include "os.h"
}
#define FIRST_X 1                               /* the numbers (USB addresses) of XInput's four, then the HID ones */
#define FIRST_H 8
#define HIDS 8
static OsPad Queue[64]; static volatile LONG QHead, QTail; static SRWLOCK QLock = SRWLOCK_INIT;
static void Put(const OsPad *e) {
    AcquireSRWLockExclusive(&QLock);
    LONG h = QHead, n = (h + 1) & 63;
    if(n != QTail) { Queue[h] = *e; MemoryBarrier(); QHead = n; }
    ReleaseSRWLockExclusive(&QLock);
}
int OsPadGet(OsPad *e) {
    LONG t = QTail;
    if(t == QHead) return 0;
    *e = Queue[t]; MemoryBarrier(); QTail = (t + 1) & 63;
    return 1;
}

/* ---- XInput ---- */
typedef DWORD (WINAPI *GetState)(DWORD, XINPUT_STATE *);
typedef DWORD (WINAPI *SetState)(DWORD, XINPUT_VIBRATION *);
static SetState XSet; static volatile LONG Rumble[4]; static HANDLE Wake;
extern "C" int OsWindowActive(void);
static void XReport(int i, const XINPUT_GAMEPAD *g) {    /* as an Xbox 360 pad's 20 bytes */
    OsPad e; memset(&e, 0, sizeof(e));
    e.kind = OSP_REPORT; e.id = FIRST_X + i; e.len = 20;
    e.data[1] = 20; e.data[2] = (uint8_t)g->wButtons; e.data[3] = (uint8_t)(g->wButtons >> 8); e.data[4] = g->bLeftTrigger; e.data[5] = g->bRightTrigger;
    memcpy(e.data + 6, &g->sThumbLX, 2); memcpy(e.data + 8, &g->sThumbLY, 2); memcpy(e.data + 10, &g->sThumbRX, 2); memcpy(e.data + 12, &g->sThumbRY, 2);
    Put(&e);
}
static DWORD WINAPI XThread(void *) {
    HMODULE m = LoadLibraryExW(L"xinput1_4.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    GetState get = m ? (GetState)(void *)GetProcAddress(m, (LPCSTR)100) : NULL;    /* with the guide button */
    if(m && !get) get = (GetState)(void *)GetProcAddress(m, "XInputGetState");
    XSet = m ? (SetState)(void *)GetProcAddress(m, "XInputSetState") : NULL;
    bool test = OsOptionText("testpad") != NULL;
    if(!get && !test) return 0;
    static bool on[4]; static XINPUT_GAMEPAD last[4]; static LONG rumbled[4]; int look = 0; ULONGLONG t0 = GetTickCount64();
    for(;;) {
        bool any = false, active = OsWindowActive() || test;
        for(int i = 0; i < 4; i++) {
            if(!on[i] && look) continue;                /* (asking for one that is not there is slow) */
            XINPUT_STATE s; memset(&s, 0, sizeof(s));
            DWORD r = get ? get(i, &s) : ERROR_DEVICE_NOT_CONNECTED;
            if(test && i == 0) {                        /* -testpad: a button at a time, and the left stick across */
                int n = (int)((GetTickCount64() - t0) / 100 % 16);
                memset(&s, 0, sizeof(s)); r = 0; s.Gamepad.wButtons = (WORD)(n == 11 ? 0 : 1 << n); s.Gamepad.sThumbLX = (SHORT)(n * 4096 - 32768); s.Gamepad.bLeftTrigger = (BYTE)(n * 16);
            }
            if(r == 0) {
                if(!on[i]) { OsPad e; memset(&e, 0, sizeof(e)); e.kind = OSP_ATTACH; e.id = FIRST_X + i; e.xbox = 1; e.vid = 0x045E; e.pid = 0x028E; Put(&e); on[i] = true; memset(&last[i], 255, sizeof(last[i])); }
                any = true;
                if(!active) memset(&s.Gamepad, 0, sizeof(s.Gamepad));       /* another window has the pads */
                if(memcmp(&s.Gamepad, &last[i], sizeof(s.Gamepad))) { last[i] = s.Gamepad; XReport(i, &s.Gamepad); }
                LONG w = active ? Rumble[i] : 0;
                if(w != rumbled[i] && XSet) { XINPUT_VIBRATION v = {(WORD)((w >> 8 & 255) * 257), (WORD)((w & 255) * 257)}; XSet(i, &v); rumbled[i] = w; }
            } else if(on[i]) { OsPad e; memset(&e, 0, sizeof(e)); e.kind = OSP_DETACH; e.id = FIRST_X + i; e.xbox = 1; Put(&e); on[i] = false; Rumble[i] = rumbled[i] = 0; }
        }
        look = look ? look - 1 : any ? 500 : 2;
        WaitForSingleObject(Wake, any ? 4 : 1000);
    }
}

/* ---- the others ---- */
static struct { HANDLE raw, file; WCHAR path[260]; uint16_t vid, pid; int out; } Hid[HIDS];
static void Attach(HANDLE raw) {
    WCHAR path[260] = L""; UINT n = 260; RID_DEVICE_INFO in; UINT z = sizeof(in); in.cbSize = sizeof(in);
    for(int i = 0; i < HIDS; i++) if(Hid[i].raw == raw) return;
    if(GetRawInputDeviceInfoW(raw, RIDI_DEVICENAME, path, &n) == (UINT)-1 || GetRawInputDeviceInfoW(raw, RIDI_DEVICEINFO, &in, &z) == (UINT)-1) return;
    if(in.dwType != RIM_TYPEHID || in.hid.usUsagePage != 1 || (in.hid.usUsage != 4 && in.hid.usUsage != 5)) return;
    if(wcsstr(path, L"IG_") || wcsstr(path, L"ig_")) return;               /* XInput has it */
    for(int i = 0; i < HIDS; i++) if(!Hid[i].raw) {
        Hid[i].raw = raw; wcscpy(Hid[i].path, path); Hid[i].vid = in.hid.dwVendorId; Hid[i].pid = in.hid.dwProductId;
        Hid[i].file = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
        OsPad e; memset(&e, 0, sizeof(e)); e.kind = OSP_ATTACH; e.id = FIRST_H + i; e.vid = Hid[i].vid; e.pid = Hid[i].pid; Put(&e);
        return;
    }
}
static void Detach(HANDLE raw) {
    for(int i = 0; i < HIDS; i++) if(Hid[i].raw && Hid[i].raw == raw) {
        OsPad e; memset(&e, 0, sizeof(e)); e.kind = OSP_DETACH; e.id = FIRST_H + i; Put(&e);
        if(Hid[i].file != INVALID_HANDLE_VALUE) CloseHandle(Hid[i].file);
        memset(&Hid[i], 0, sizeof(Hid[i]));
    }
}
extern "C" void OsPadChange(uint64_t raw, int there) { if(there) Attach((HANDLE)raw); else Detach((HANDLE)raw); SetEvent(Wake); }
extern "C" void OsPadInput(uint64_t input) {    /* WM_INPUT, in the window's thread */
    static union { RAWINPUT r; BYTE b[4096]; } u; UINT n = sizeof(u);
    if(GetRawInputData((HRAWINPUT)input, RID_INPUT, &u, &n, sizeof(RAWINPUTHEADER)) == (UINT)-1 || u.r.header.dwType != RIM_TYPEHID) return;
    for(int i = 0; i < HIDS; i++) if(Hid[i].raw && Hid[i].raw == u.r.header.hDevice)
        for(DWORD k = 0; k < u.r.data.hid.dwCount; k++) {
            const BYTE *p = u.r.data.hid.bRawData + k * u.r.data.hid.dwSizeHid; DWORD z = u.r.data.hid.dwSizeHid;
            if(z && !p[0]) p++, z--;                    /* no report ID: USB sends none */
            OsPad e; memset(&e, 0, sizeof(e)); e.kind = OSP_REPORT; e.id = FIRST_H + i; e.len = z > sizeof(e.data) ? sizeof(e.data) : z;
            memcpy(e.data, p, e.len); Put(&e);
        }
}
static DWORD WINAPI Send(void *p) {             /* a report to a pad, on a pool thread */
    struct S { int i, len; BYTE b[80]; } *s = (S *)p; OVERLAPPED o; DWORD n; memset(&o, 0, sizeof(o));
    HANDLE f = Hid[s->i].file;
    o.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    if(f && f != INVALID_HANDLE_VALUE && !WriteFile(f, s->b, s->len, NULL, &o) && GetLastError() == ERROR_IO_PENDING && WaitForSingleObject(o.hEvent, 500) != WAIT_OBJECT_0) { CancelIoEx(f, &o); GetOverlappedResult(f, &o, &n, TRUE); }
    CloseHandle(o.hEvent); free(s);
    return 0;
}
extern "C" int OsPadSend(int id, int report, const void *data, int len) {
    struct S { int i, len; BYTE b[80]; } *s; int i = id - FIRST_H;
    if(i < 0 || i >= HIDS || !Hid[i].raw || len > 63 || !(s = (S *)calloc(1, sizeof(S)))) return 0;
    s->i = i; s->b[0] = (BYTE)report; memcpy(s->b + 1, data, len);
    s->len = Hid[i].vid == 0x054C ? 32 : 64;    /* its output reports' length: a DualShock 4's 32, the others' 64 */
    if(!QueueUserWorkItem(Send, s, 0)) { free(s); return 0; }
    return 1;
}
extern "C" void OsPadRumble(int id, int left, int right) {
    int i = id - FIRST_X;
    if(i >= 0 && i < 4) Rumble[i] = left << 8 | right;
}
extern "C" void OsPadStart(void *window) {
    RAWINPUTDEVICE r[2] = {{1, 4, RIDEV_DEVNOTIFY, (HWND)window}, {1, 5, RIDEV_DEVNOTIFY, (HWND)window}};
    Wake = CreateEventW(NULL, FALSE, FALSE, NULL);
    RegisterRawInputDevices(r, 2, sizeof(r[0]));        /* (those there now are told of too) */
    CreateThread(NULL, 0, XThread, NULL, 0, NULL);
}
