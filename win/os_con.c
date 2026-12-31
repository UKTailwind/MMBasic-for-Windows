/* The console: a network port on this PC only (-port n), as a board's serial port is to a terminal program or to the
   conformance suite, and the terminal the program was started from (-console). */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include "os.h"

/* two rings, each with one writer and one reader, so neither needs a lock */
#define RXN 65536
#define TXN (1 << 20)
static volatile uint8_t Rx[RXN]; static volatile LONG RxHead, RxTail;
static uint8_t Tx[TXN]; static volatile LONG TxHead, TxTail;
static HANDLE TxEvent;
static volatile SOCKET Client = INVALID_SOCKET;
static int Terminal;

static void Received(int c) {
    LONG n = (RxHead + 1) & (RXN - 1);
    while(n == RxTail) Sleep(1);
    Rx[RxHead] = (uint8_t)c;
    MemoryBarrier();
    RxHead = n;
}
int OsConsoleGet(void) {
    if(RxHead == RxTail) return -1;
    int c = Rx[RxTail];
    RxTail = (RxTail + 1) & (RXN - 1);
    return c;
}
int OsConsoleHas(int c) {                       /* c is waiting: what comes before it is dropped */
    for(LONG i = RxTail; i != RxHead; i = (i + 1) & (RXN - 1)) if(Rx[i] == c) { RxTail = i; return 1; }
    return 0;
}
void OsConsolePut(int c) {                      /* (in the interrupt thread: with no room it is lost, never waited for) */
    LONG n = (TxHead + 1) & (TXN - 1);
    if(n == TxTail || (!Terminal && Client == INVALID_SOCKET)) return;
    Tx[TxHead] = (uint8_t)c;
    MemoryBarrier();
    TxHead = n;
}
void OsConsoleFlush(void) { if(TxHead != TxTail && TxEvent) SetEvent(TxEvent); }

int OsConsoleBusy(void) { return TxHead != TxTail; }      /* something printed has not gone out yet */

static DWORD WINAPI Sender(void *a) {
    (void)a;
    for(;;) {
        WaitForSingleObject(TxEvent, 50);
        while(TxHead != TxTail) {
            LONG t = TxTail, h = TxHead, n = h > t ? h - t : TXN - t;
            if(Client != INVALID_SOCKET) { int s = send(Client, (char *)Tx + t, n > 65536 ? 65536 : n, 0); if(s > 0) n = s; }
            else if(Terminal) { DWORD w; WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), Tx + t, n, &w, NULL); }
            TxTail = (t + n) & (TXN - 1);
        }
    }
    return 0;
}
static DWORD WINAPI Listener(void *a) {
    int port = (int)(intptr_t)a;
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    struct sockaddr_in ad = {0};
    BOOL one = TRUE;
    ad.sin_family = AF_INET; ad.sin_port = htons((u_short)port); ad.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (char *)&one, sizeof(one));
    if(bind(s, (struct sockaddr *)&ad, sizeof(ad)) || listen(s, 1)) { OsLog("console port %d: error %d", port, WSAGetLastError()); return 1; }
    OsLog("console on port %d", port);
    for(;;) {
        char b[4096]; int n;
        SOCKET c = accept(s, NULL, NULL);
        if(c == INVALID_SOCKET) { Sleep(100); continue; }
        setsockopt(c, IPPROTO_TCP, TCP_NODELAY, (char *)&one, sizeof(one));
        Client = c;
        while((n = recv(c, b, sizeof(b), 0)) > 0) for(int i = 0; i < n; i++) Received((uint8_t)b[i]);
        Client = INVALID_SOCKET;
        Sleep(20);                              /* (the sender out of it) */
        closesocket(c);
    }
}
static DWORD WINAPI Keys(void *a) {
    uint8_t b[256]; DWORD n;
    (void)a;
    while(ReadFile(GetStdHandle(STD_INPUT_HANDLE), b, sizeof(b), &n, NULL) && n) for(DWORD i = 0; i < n; i++) Received(b[i]);
    return 0;
}
static DWORD OldIn, OldOut;
static void Restore(void) { SetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), OldIn); SetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), OldOut); }
void OsConsoleStart(void) {
    const char *p = OsOptionText("port");
    TxEvent = CreateEventW(NULL, FALSE, FALSE, NULL);
    if(OsOptionText("console")) {
        HANDLE in = GetStdHandle(STD_INPUT_HANDLE), out = GetStdHandle(STD_OUTPUT_HANDLE); DWORD m;
        if(GetFileType(in) == FILE_TYPE_UNKNOWN && GetFileType(out) == FILE_TYPE_UNKNOWN) {     /* a program with a window has no terminal of its own */
            if(!AttachConsole(ATTACH_PARENT_PROCESS)) AllocConsole();
            in = CreateFileW(L"CONIN$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
            out = CreateFileW(L"CONOUT$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
            SetStdHandle(STD_INPUT_HANDLE, in); SetStdHandle(STD_OUTPUT_HANDLE, out);
        }
        Terminal = 1;
        if(GetConsoleMode(in, &OldIn) && GetConsoleMode(out, &OldOut)) {
            atexit(Restore);
            SetConsoleMode(in, ENABLE_VIRTUAL_TERMINAL_INPUT);
            SetConsoleMode(out, ENABLE_PROCESSED_OUTPUT | ENABLE_WRAP_AT_EOL_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
        }
        (void)m;
        CreateThread(NULL, 0, Keys, NULL, 0, NULL);
    }
    if(p && atoi(p)) CreateThread(NULL, 0, Listener, (void *)(intptr_t)atoi(p), 0, NULL);
    CreateThread(NULL, 0, Sender, NULL, 0, NULL);
}
