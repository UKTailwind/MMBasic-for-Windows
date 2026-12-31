/* Linux: the serial ports, for win/com.c. A port's number, for OPEN "COMn:...", is by a fixed rule, as Linux gives them names and not numbers:
       COM1, 2    /dev/ttyS0, 1       the computer's own; on a Raspberry Pi COM1 is the one on pins 8 and 10 of its connector, and there is no COM2
       COM4 on    /dev/ttyUSB0 on     a USB adapter's (CH340, FTDI, CP210x, PL2303): as a CMM2's USB serial devices
       COM21 on   /dev/ttyACM0 on     what is a serial port itself on USB (a Pico, an Arduino, a CMM2's own USB socket)
       COM41 on   /dev/ttyS0 on       the computer's others
       COM61 on   /dev/ttyAMA0 on     a Raspberry Pi's others
       COM81 on   /dev/rfcomm0 on     by Bluetooth
   Each open port has a thread that reads it into a ring and one that writes from a ring; the interpreter's thread is at the other end of both,
   so no lock is needed. */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <asm/termbits.h>
#include <sys/eventfd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include "os.h"
#include "lin.h"
#define RXN 65536                               /* powers of two */
#define TXN 4096
typedef struct {
    int f, stop, more, tty; pthread_t rt, wt;
    volatile uint32_t rxh, rxt, txh, txt; volatile int sending, lost;
    uint8_t rx[RXN], tx[TXN];
} Com;
static Com *Ports[OSCOMS + 1];
volatile int OsComNews;                         /* something has come, or gone, or a port was lost */
#define BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)
static const struct { const char *name; int from, n; } Rule[] = {{"ttyUSB", 4, 17}, {"ttyACM", 21, 20}, {"ttyS", 41, 20}, {"ttyAMA", 61, 20}, {"rfcomm", 81, 20}};

static const char *TestPort(int n) {            /* -compipe n=/dev/pts/5,m=/dev/pts/6: ports that are something else, for tests */
    static char name[OSCOMS + 1][64];
    const char *p = OsOptionText("compipe"), *e;
    for(; p && *p; p = *e ? e + 1 : e) {
        e = p + strcspn(p, ",");
        const char *q = strchr(p, '=');
        if(n >= 0 && n <= OSCOMS && atoi(p) == n && q && q < e) { snprintf(name[n], sizeof(name[n]), "%.*s", (int)(e - q - 1), q + 1); return name[n]; }
    }
    return NULL;
}
static int Name(int n, char *dev) {             /* its name in /dev, or 0: no such number */
    const char *own = OsPinSerial();
    if(n == 1 || n == 2) return OsPins() ? (n == 1 && own ? sprintf(dev, "%s", own) : 0) : sprintf(dev, "ttyS%d", n - 1);
    for(unsigned i = 0; i < sizeof(Rule) / sizeof(Rule[0]); i++) if(n >= Rule[i].from && n < Rule[i].from + Rule[i].n) {
        int k = sprintf(dev, "%s%d", Rule[i].name, n - Rule[i].from);
        return OsPins() ? (own && !strcmp(own, dev) ? 0 : k) : n == 41 || n == 42 ? 0 : k;       /* (not a second time) */
    }
    return 0;
}
static int Line(const char *path, char *b, int n) {         /* a file's first line */
    FILE *f = fopen(path, "re"); char *r;
    *b = 0;
    if(!f) return 0;
    r = fgets(b, n, f); fclose(f);
    b[strcspn(b, "\r\n")] = 0;
    return r != NULL && *b;
}
int OsComThere(int n) {
    char d[32], p[100], t[16];
    if(n < 1 || n > OSCOMS) return 0;
    if(TestPort(n)) return 1;
    if(!Name(n, d)) return 0;
    sprintf(p, "/dev/%s", d);
    if(access(p, F_OK)) return 0;
    if(strncmp(d, "ttyS", 4)) return 1;
    sprintf(p, "/sys/class/tty/%s/type", d);    /* (Linux has names for ports that no computer has any more: their type is 0) */
    return Line(p, t, sizeof(t)) && atoi(t) != 0;
}
int OsComName(int k, char *port, char *name) {  /* a serial port and what it is, "COM21" and "/dev/ttyACM0, Pico": k from 0; 0 at the end */
    for(int n = 1; n <= 100; n++) if(OsComThere(n) && !k--) {
        char d[32], p[160], a[80] = "", b[80] = ""; const char *t = TestPort(n);
        sprintf(port, "COM%d", n);
        if(t) { snprintf(name, 200, "%s", t); return 1; }
        Name(n, d);
        for(int up = 0; up < 3 && !*b; up++) {  /* the USB device's own name, some folders up */
            static const char *const w[] = {"..", "../..", "../../.."};
            sprintf(p, "/sys/class/tty/%s/device/%s/product", d, w[up]);
            if(Line(p, b, sizeof(b))) { sprintf(p, "/sys/class/tty/%s/device/%s/manufacturer", d, w[up]); Line(p, a, sizeof(a)); }
        }
        if(*a && !strncmp(a, b, strlen(a))) *a = 0;         /* (already in the name) */
        snprintf(name, 200, "/dev/%s%s%s%s%s", d, *b ? "  " : "", a, *a ? " " : "", b);
        return 1;
    }
    return 0;
}

static void *Reader(void *p) {
    Com *c = p; uint8_t b[4096]; struct pollfd w[2] = {{c->f, POLLIN, 0}, {c->stop, POLLIN, 0}};
    for(;;) {
        uint32_t room = RXN - 1 - ((c->rxh - c->rxt) & (RXN - 1));
        w[0].events = room ? POLLIN : 0;        /* (the program is not reading: Linux holds the rest) */
        if(poll(w, 2, room ? -1 : 1) < 0 && errno != EINTR) break;
        if(w[1].revents) break;
        if(!room) continue;
        ssize_t n = read(c->f, b, room < sizeof(b) ? room : sizeof(b));
        if(n < 0 && (errno == EAGAIN || errno == EINTR)) continue;
        if(n <= 0) { c->lost = 1; BARRIER(); OsComNews = 1; OsTickWake(); break; }          /* unplugged */
        for(ssize_t i = 0; i < n; i++) c->rx[(c->rxh + i) & (RXN - 1)] = b[i];
        BARRIER();
        c->rxh = (c->rxh + n) & (RXN - 1);
        BARRIER();
        OsComNews = 1;
    }
    return NULL;
}
static void *Writer(void *p) {
    Com *c = p; struct pollfd w[2] = {{c->more, POLLIN, 0}, {c->stop, POLLIN, 0}}, o[2] = {{c->f, POLLOUT, 0}, {c->stop, POLLIN, 0}}; uint64_t v;
    for(;;) {
        if(poll(w, 2, -1) < 0 && errno != EINTR) break;
        if(w[1].revents) break;
        if(!(w[0].revents & POLLIN) || read(c->more, &v, 8) != 8) continue;
        do {
            c->sending = 1; BARRIER();
            while(c->txt != c->txh && !c->lost) {
                uint32_t t = c->txt, n = c->txh >= t ? c->txh - t : TXN - t;
                BARRIER();
                poll(o, 2, -1);
                if(o[1].revents) return NULL;
                ssize_t d = write(c->f, c->tx + t, n);
                if(d < 0 && (errno == EAGAIN || errno == EINTR)) continue;
                if(d <= 0) { c->lost = 1; break; }
                if(d == (ssize_t)n && ((t + n) & (TXN - 1)) == c->txh && c->tty) ioctl(c->f, TCSBRK, 1);          /* (the last of it: "all sent" when it is on the wire) */
                BARRIER();
                c->txt = (t + d) & (TXN - 1);
            }
            c->sending = 0; BARRIER(); OsComNews = 1;
            BARRIER();
        } while(c->txt != c->txh && !c->lost);  /* written as it stopped */
    }
    return NULL;
}
void OsComClose(int n) {
    Com *c = n < 1 || n > OSCOMS ? NULL : Ports[n]; uint64_t one = 1;
    if(!c) return;
    Ports[n] = NULL;
    if(c->tty) ioctl(c->f, TCFLSH, TCOFLUSH);   /* (the writer's wait for the wire ends) */
    if(write(c->stop, &one, 8)) {}
    pthread_join(c->rt, NULL); pthread_join(c->wt, NULL);
    if(c->tty) ioctl(c->f, TIOCNXCL);
    close(c->f); close(c->stop); close(c->more);
    munmap(c, sizeof(Com));
}
/* parity: 0 none, 1 odd, 2 even; stop: 1 or 2 */
int OsComOpen(int n, int baud, int bits, int parity, int stop) {
    char d[40]; const char *test = TestPort(n); struct termios2 t, got; int f, lines = TIOCM_DTR | TIOCM_RTS;
    if(n < 1 || n > OSCOMS) return OSCOM_NONE;
    OsComClose(n);
    strcpy(d, "/dev/");
    if(!test && !Name(n, d + 5)) return OSCOM_NONE;
    f = open(test ? test : d, O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
    if(f < 0) { OsLog("%s: %s", test ? test : d, strerror(errno)); return errno == EBUSY ? OSCOM_BUSY : errno == EACCES || errno == EPERM ? OSCOM_DENIED : OSCOM_NONE; }
    int tty = !ioctl(f, TCGETS2, &t);
    if(!tty && !test) { close(f); return OSCOM_NONE; }
    if(tty) {
        ioctl(f, TIOCEXCL);
        memset(&t, 0, sizeof(t));
        t.c_cflag = BOTHER | CREAD | CLOCAL | (bits == 5 ? CS5 : bits == 6 ? CS6 : bits == 7 ? CS7 : CS8) | (parity ? PARENB : 0) | (parity == 1 ? PARODD : 0) | (stop == 2 ? CSTOPB : 0);
        t.c_iflag = IGNBRK | (parity ? INPCK : 0);
        t.c_ispeed = t.c_ospeed = baud; t.c_cc[VMIN] = 1;
        if(ioctl(f, TCSETS2, &t) || ioctl(f, TCGETS2, &got) || (!test && ((got.c_cflag ^ t.c_cflag) & (CSIZE | CSTOPB | PARENB | PARODD) || (long long)got.c_ospeed * 100 < baud * 95LL || (long long)got.c_ospeed * 100 > baud * 105LL))) { ioctl(f, TIOCNXCL); close(f); return OSCOM_REFUSED; }
        ioctl(f, TIOCMBIS, &lines);
        ioctl(f, TCFLSH, TCIOFLUSH);
    }
    Com *c = mmap(NULL, sizeof(Com), PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    c->f = f; c->tty = tty; c->stop = eventfd(0, EFD_CLOEXEC); c->more = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    c->rt = OsThreadOf(Reader, c); c->wt = OsThreadOf(Writer, c);
    Ports[n] = c;
    return 0;
}
int OsComOpened(int n) { return Ports[n] != NULL; }
int OsComAlive(int n) { return Ports[n] && !Ports[n]->lost; }
int OsComRead(int n, void *buf, int max) {
    Com *c = Ports[n]; int i = 0;
    if(!c) return 0;
    uint32_t t = c->rxt, h = c->rxh;
    BARRIER();
    while(i < max && t != h) { ((uint8_t *)buf)[i++] = c->rx[t]; t = (t + 1) & (RXN - 1); }
    BARRIER();
    c->rxt = t;
    return i;
}
int OsComWaiting(int n) { Com *c = Ports[n]; return c ? (c->txh - c->txt) & (TXN - 1) : 0; }    /* still to be sent */
int OsComWrite(int n, const void *buf, int len) {
    Com *c = Ports[n]; int i = 0; uint64_t one = 1;
    if(!c) return 0;
    uint32_t h = c->txh;
    for(; i < len && ((h + 1) & (TXN - 1)) != c->txt; h = (h + 1) & (TXN - 1)) c->tx[h] = ((const uint8_t *)buf)[i++];
    BARRIER();
    c->txh = h;
    BARRIER();
    if(i && !c->sending && write(c->more, &one, 8)) {}
    return i;
}
void OsComBreak(int n, int on) { Com *c = Ports[n]; if(c && c->tty) ioctl(c->f, on ? TIOCSBRK : TIOCCBRK); }
