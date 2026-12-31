/* The PC's serial ports, for com.c. Each open port has a thread that reads it into a ring and one that writes from a
   ring; the interpreter's thread is at the other end of both, so no lock is needed. */
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "os.h"
#define RXN 65536                               /* powers of two */
#define TXN 4096
typedef struct {
    HANDLE h, stop, more, rt, wt;
    volatile LONG rxh, rxt, txh, txt, sending, lost;
    int pipe, looks;
    uint8_t rx[RXN], tx[TXN];
} Com;
static Com *Ports[OSCOMS + 1];
volatile int OsComNews;                         /* something has come, or gone, or a port was lost */

static const char *TestPipe(int n) {            /* -compipe n=\\.\pipe\name: a port that is a pipe, for tests */
    const char *p = OsOptionText("compipe");
    if(!p || atoi(p) != n || !(p = strchr(p, '='))) return NULL;
    return p + 1;
}
int OsComThere(int n) {
    char name[16], to[512];
    if(n < 1 || n > OSCOMS) return 0;
    if(TestPipe(n)) return 1;
    snprintf(name, sizeof(name), "COM%d", n);
    return QueryDosDeviceA(name, to, sizeof(to)) != 0;
}
static DWORD Wait(Com *c, OVERLAPPED *o, BOOL ok, DWORD *n) {      /* 0: done, else an error; it ends if the port is closed */
    if(!ok && GetLastError() != ERROR_IO_PENDING) return GetLastError() ? GetLastError() : ERROR_GEN_FAILURE;
    HANDLE w[2] = {o->hEvent, c->stop};
    if(WaitForMultipleObjects(2, w, FALSE, INFINITE) != WAIT_OBJECT_0) { CancelIoEx(c->h, o); GetOverlappedResult(c->h, o, n, TRUE); return ERROR_OPERATION_ABORTED; }
    return GetOverlappedResult(c->h, o, n, FALSE) ? 0 : GetLastError() ? GetLastError() : ERROR_GEN_FAILURE;
}
static int OnWine(void) { return GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "wine_get_version") != NULL; }
static DWORD WINAPI Reader(void *p) {
    Com *c = p; uint8_t b[4096]; OVERLAPPED o = {0};
    o.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    for(;;) {
        DWORD n = 0, room = RXN - 1 - ((c->rxh - c->rxt) & (RXN - 1));
        if(WaitForSingleObject(c->stop, room ? 0 : 1) == WAIT_OBJECT_0) break;
        if(!room) continue;                     /* the program is not reading: Windows holds the rest */
        ResetEvent(o.hEvent);
        DWORD e = Wait(c, &o, ReadFile(c->h, b, room < sizeof(b) ? room : sizeof(b), NULL, &o), &n);
        if(e == ERROR_OPERATION_ABORTED && WaitForSingleObject(c->stop, 0) == WAIT_OBJECT_0) break;
        if(e) {                                 /* unplugged; or a break or a framing error, which is cleared */
            DWORD er; COMSTAT s;
            if(!c->pipe && ClearCommError(c->h, &er, &s)) { Sleep(1); continue; }
            c->lost = 1; OsComNews = 1; break;
        }
        for(DWORD i = 0; i < n; i++) c->rx[(c->rxh + i) & (RXN - 1)] = b[i];
        MemoryBarrier();
        c->rxh = (c->rxh + n) & (RXN - 1);
        if(n) OsComNews = 1;
        else if(c->looks) WaitForSingleObject(c->stop, 1);
    }
    CloseHandle(o.hEvent);
    return 0;
}
static DWORD WINAPI Writer(void *p) {
    Com *c = p; OVERLAPPED o = {0}; HANDLE w[2] = {c->more, c->stop};
    o.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    while(WaitForMultipleObjects(2, w, FALSE, INFINITE) == WAIT_OBJECT_0) {
      again:
        while(c->txt != c->txh && !c->lost) {
            LONG t = c->txt, n = c->txh >= t ? c->txh - t : TXN - t; DWORD d = 0;
            c->sending = 1; ResetEvent(o.hEvent);
            DWORD e = Wait(c, &o, WriteFile(c->h, c->tx + t, n, NULL, &o), &d);
            if(e == ERROR_OPERATION_ABORTED && WaitForSingleObject(c->stop, 0) == WAIT_OBJECT_0) break;
            if(e) { DWORD er; COMSTAT s; if(c->pipe || !ClearCommError(c->h, &er, &s)) { c->lost = 1; break; } }
            c->txt = (t + (e ? n : (LONG)d)) & (TXN - 1);
        }
        c->sending = 0; OsComNews = 1;
        MemoryBarrier();
        if(c->txt != c->txh && !c->lost && WaitForSingleObject(c->stop, 0) != WAIT_OBJECT_0) goto again;     /* written as it stopped */
    }
    CloseHandle(o.hEvent);
    return 0;
}
void OsComClose(int n) {
    Com *c = n < 1 || n > OSCOMS ? NULL : Ports[n];
    if(!c) return;
    Ports[n] = NULL;
    SetEvent(c->stop);
    HANDLE t[2] = {c->rt, c->wt};
    WaitForMultipleObjects(2, t, TRUE, 3000);
    CloseHandle(c->rt); CloseHandle(c->wt); CloseHandle(c->stop); CloseHandle(c->more); CloseHandle(c->h);
    VirtualFree(c, 0, MEM_RELEASE);
}
/* parity: 0 none, 1 odd, 2 even; stop: 1 or 2 */
int OsComOpen(int n, int baud, int bits, int parity, int stop) {
    char name[64]; DCB d; COMMTIMEOUTS t = {MAXDWORD, MAXDWORD, 60000, 0, 0};
    const char *pipe = TestPipe(n);
    if(n < 1 || n > OSCOMS) return OSCOM_NONE;
    OsComClose(n);
    if(pipe) snprintf(name, sizeof(name), "%s", pipe); else snprintf(name, sizeof(name), "\\\\.\\COM%d", n);
    HANDLE h = CreateFileA(name, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
    if(h == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_ACCESS_DENIED || GetLastError() == ERROR_SHARING_VIOLATION ? OSCOM_BUSY : OSCOM_NONE;
    if(!pipe) {
        SetupComm(h, 16384, 16384);
        memset(&d, 0, sizeof(d)); d.DCBlength = sizeof(d);
        if(!GetCommState(h, &d)) { CloseHandle(h); return OSCOM_NONE; }
        d.BaudRate = baud; d.ByteSize = bits; d.Parity = parity == 1 ? ODDPARITY : parity == 2 ? EVENPARITY : NOPARITY; d.StopBits = stop == 2 ? TWOSTOPBITS : ONESTOPBIT;
        d.fBinary = 1; d.fParity = parity != 0; d.fOutxCtsFlow = d.fOutxDsrFlow = d.fDsrSensitivity = d.fOutX = d.fInX = d.fErrorChar = d.fNull = d.fAbortOnError = 0;
        d.fDtrControl = DTR_CONTROL_ENABLE; d.fRtsControl = RTS_CONTROL_ENABLE;
        if(!SetCommState(h, &d)) { CloseHandle(h); return OSCOM_REFUSED; }
        /* Windows ends a read at the first bytes to come. Wine does not know that form of the times, and would keep them for a minute: there it looks each millisecond */
        if(OnWine()) t.ReadTotalTimeoutMultiplier = t.ReadTotalTimeoutConstant = 0;
        SetCommTimeouts(h, &t);
        PurgeComm(h, PURGE_RXCLEAR | PURGE_TXCLEAR);
    }
    Com *c = VirtualAlloc(NULL, sizeof(Com), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if(!c) { CloseHandle(h); return OSCOM_NONE; }
    c->h = h; c->pipe = pipe != NULL; c->looks = !pipe && OnWine();
    c->stop = CreateEventW(NULL, TRUE, FALSE, NULL); c->more = CreateEventW(NULL, FALSE, FALSE, NULL);
    c->rt = CreateThread(NULL, 0, Reader, c, 0, NULL); c->wt = CreateThread(NULL, 0, Writer, c, 0, NULL);
    SetThreadPriority(c->rt, THREAD_PRIORITY_ABOVE_NORMAL); SetThreadPriority(c->wt, THREAD_PRIORITY_ABOVE_NORMAL);
    Ports[n] = c;
    return 0;
}
int OsComOpened(int n) { return Ports[n] != NULL; }
int OsComAlive(int n) { return Ports[n] && !Ports[n]->lost; }
int OsComRead(int n, void *buf, int max) {
    Com *c = Ports[n]; int i = 0;
    if(!c) return 0;
    LONG t = c->rxt, h = c->rxh;
    MemoryBarrier();
    while(i < max && t != h) { ((uint8_t *)buf)[i++] = c->rx[t]; t = (t + 1) & (RXN - 1); }
    MemoryBarrier();
    c->rxt = t;
    return i;
}
int OsComWaiting(int n) { Com *c = Ports[n]; return c ? (c->txh - c->txt) & (TXN - 1) : 0; }    /* still to be sent */
int OsComWrite(int n, const void *buf, int len) {
    Com *c = Ports[n]; int i = 0;
    if(!c) return 0;
    LONG h = c->txh;
    for(; i < len && ((h + 1) & (TXN - 1)) != c->txt; h = (h + 1) & (TXN - 1)) c->tx[h] = ((const uint8_t *)buf)[i++];
    MemoryBarrier();
    c->txh = h;
    MemoryBarrier();
    if(i && !c->sending) SetEvent(c->more);
    return i;
}
void OsComBreak(int n, int on) { Com *c = Ports[n]; if(c && !c->pipe) { if(on) SetCommBreak(c->h); else ClearCommBreak(c->h); } }
