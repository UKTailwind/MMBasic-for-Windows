/* Linux: the console: a network port on this PC only (-port n), as a board's serial port is to a terminal program or to the
   conformance suite, and the terminal the program was started from (-console). */
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include "os.h"
#include "lin.h"

/* two rings, each with one writer and one reader, so neither needs a lock */
#define RXN 65536
#define TXN (1 << 20)
static uint8_t Rx[RXN], Tx[TXN]; static volatile uint32_t RxHead, RxTail, TxHead, TxTail, More;
static volatile int Client = -1; static int Terminal;
#define BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)

static void Received(int c) {
    uint32_t n = (RxHead + 1) & (RXN - 1);
    while(n == RxTail) OsSleepMs(1);
    Rx[RxHead] = (uint8_t)c;
    BARRIER();
    RxHead = n;
}
int OsConsoleGet(void) {
    if(RxHead == RxTail) return -1;
    BARRIER();
    int c = Rx[RxTail];
    BARRIER();
    RxTail = (RxTail + 1) & (RXN - 1);
    return c;
}
int OsConsoleHas(int c) {                       /* c is waiting: what comes before it is dropped */
    uint32_t h = RxHead; BARRIER();
    for(uint32_t i = RxTail; i != h; i = (i + 1) & (RXN - 1)) if(Rx[i] == c) { RxTail = i; return 1; }
    return 0;
}
void OsConsolePut(int c) {                      /* (in an interrupt: with no room it is lost, never waited for) */
    uint32_t n = (TxHead + 1) & (TXN - 1);
    if(n == TxTail || (!Terminal && Client < 0)) return;
    Tx[TxHead] = (uint8_t)c;
    BARRIER();
    TxHead = n;
}
void OsConsoleFlush(void) { if(TxHead != TxTail) OsWake(&More); }
int OsConsoleBusy(void) { return TxHead != TxTail; }      /* something printed has not gone out yet */

static void *Sender(void *a) {
    (void)a;
    for(;;) {
        uint32_t was = More;
        if(TxHead == TxTail) OsWaitFor(&More, was, 50);
        while(TxHead != TxTail) {
            uint32_t t = TxTail, h = TxHead; ssize_t n = h > t ? h - t : TXN - t, s; int c = Client;
            BARRIER();
            if(c >= 0) { s = send(c, Tx + t, n > 65536 ? 65536 : n, MSG_NOSIGNAL); if(s > 0) n = s; }
            else if(Terminal) { s = write(1, Tx + t, n); if(s > 0) n = s; else if(errno == EAGAIN) { OsSleepMs(1); continue; } }
            BARRIER();
            TxTail = (t + n) & (TXN - 1);
        }
    }
    return NULL;
}
static void *Listener(void *a) {
    int port = (int)(intptr_t)a, one = 1, s = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    struct sockaddr_in ad = {.sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    if(bind(s, (struct sockaddr *)&ad, sizeof(ad)) || listen(s, 1)) { OsLog("console port %d: %s", port, strerror(errno)); return NULL; }
    OsLog("console on port %d", port);
    for(;;) {
        uint8_t b[4096]; ssize_t n;
        int c = accept4(s, NULL, NULL, SOCK_CLOEXEC);
        if(c < 0) { OsSleepMs(100); continue; }
        setsockopt(c, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
        Client = c;
        while((n = recv(c, b, sizeof(b), 0)) > 0) for(int i = 0; i < n; i++) Received(b[i]);
        Client = -1;
        OsSleepMs(20);                          /* (the sender out of it) */
        close(c);
    }
}
static void *Keys(void *a) {
    uint8_t b[256]; ssize_t n;
    (void)a;
    while((n = read(0, b, sizeof(b))) > 0 || (n < 0 && errno == EINTR)) for(int i = 0; i < n; i++) Received(b[i]);
    return NULL;
}
static struct termios Old; static volatile int Raw;
void OsConsoleRestore(void) { if(Raw) { Raw = 0; tcsetattr(0, TCSANOW, &Old); if(write(1, "\r\n", 2)) {} } }
static void Ended(int s) { OsConsoleRestore(); _exit(128 + s); }
void OsConsoleStart(void) {
    const char *p = OsOptionText("port");
    if(OsOptionText("console")) {
        Terminal = 1;
        if(isatty(0) && !tcgetattr(0, &Old)) {
            struct termios t = Old;
            cfmakeraw(&t);
            Raw = 1; atexit(OsConsoleRestore); tcsetattr(0, TCSANOW, &t);
            signal(SIGTERM, Ended); signal(SIGHUP, Ended);
        }
        OsThread(Keys, NULL);
    }
    if(p && atoi(p)) OsThread(Listener, (void *)(intptr_t)atoi(p));
    OsThread(Sender, NULL);
}
