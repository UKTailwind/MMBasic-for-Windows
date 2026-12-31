/* Linux: the network (win/os_net.h, whose calls these are). */
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <netdb.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/ip_icmp.h>
#include <netinet/tcp.h>
#include <netpacket/packet.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include "os.h"
#include "os_net.h"
#include "lin.h"

/* the lock: the interpreter's thread holds it only with its interrupts off, so that no reset comes in the middle */
extern volatile uint32_t WinPrimask;
static pthread_mutex_t L = PTHREAD_MUTEX_INITIALIZER;
#define HOLD() (WinPrimask++, pthread_mutex_lock(&L))
#define LET() (pthread_mutex_unlock(&L), WinPrimask--)
int OsLocal;                                    /* -local: the servers answer this PC alone (the tests) */
static volatile uint32_t Era;                   /* a reset's: an answer from before it is dropped */

/* ---- this PC's addresses, looked at every 2 s ---- */
static NetHere Here;
static uint32_t Route(const char *name) {       /* the gateway, of the network name if there is one */
    FILE *f = fopen("/proc/net/route", "re"); char l[256], n[32]; unsigned to, gw, best = 0;
    if(!f) return 0;
    while(fgets(l, sizeof(l), f)) if(sscanf(l, "%31s %x %x", n, &to, &gw) == 3 && !to && gw && (!strcmp(n, name) || !best)) best = gw;
    fclose(f);
    return best;
}
static uint32_t Dns(void) {
    static const char *const from[] = {"/run/systemd/resolve/resolv.conf", "/etc/resolv.conf"}; uint32_t ip = 0;        /* (the second may name only a helper of this PC's own) */
    for(int k = 0; k < 2 && !ip; k++) {
        FILE *f = fopen(from[k], "re"); char l[256], a[64]; struct in_addr n;
        while(f && !ip && fgets(l, sizeof(l), f)) if(sscanf(l, "nameserver %63s", a) == 1 && inet_pton(AF_INET, a, &n) == 1) ip = n.s_addr;
        if(f) fclose(f);
    }
    return ip;
}
static struct sockaddr_in Addr(uint32_t ip, int port) { return (struct sockaddr_in){.sin_family = AF_INET, .sin_addr.s_addr = ip, .sin_port = htons(port)}; }
static void Look(void) {
    struct ifaddrs *a, *x, *y; NetHere h = {0}; struct sockaddr_in to = Addr(htonl(0x08080808), 53), me; socklen_t z = sizeof(me); uint32_t best = 0;
    int s = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);              /* (the way out: nothing is sent) */
    if(s >= 0) { if(!connect(s, (void *)&to, sizeof(to)) && !getsockname(s, (void *)&me, &z)) best = me.sin_addr.s_addr; close(s); }
    if(getifaddrs(&a)) return;
    for(int pass = 0; pass < 2 && !h.up; pass++)                        /* the way out, any at all */
        for(x = a; x; x = x->ifa_next) {
            if(!x->ifa_addr || x->ifa_addr->sa_family != AF_INET || !(x->ifa_flags & IFF_UP) || (x->ifa_flags & IFF_LOOPBACK)) continue;
            uint32_t ip = ((struct sockaddr_in *)x->ifa_addr)->sin_addr.s_addr;
            if(pass == 0 && ip != best) continue;
            h.up = 1; h.ip = ip;
            if(x->ifa_netmask) h.mask = ((struct sockaddr_in *)x->ifa_netmask)->sin_addr.s_addr;
            h.gw = Route(x->ifa_name); h.dns = Dns();
            for(y = a; y; y = y->ifa_next) if(y->ifa_addr && y->ifa_addr->sa_family == AF_PACKET && !strcmp(y->ifa_name, x->ifa_name) && ((struct sockaddr_ll *)y->ifa_addr)->sll_halen == 6) memcpy(h.mac, ((struct sockaddr_ll *)y->ifa_addr)->sll_addr, 6);
            break;
        }
    freeifaddrs(a);
    if(OsLocal) { h.up = 1; h.ip = htonl(INADDR_LOOPBACK); h.mask = htonl(0xFF000000); }
    pthread_mutex_lock(&L); Here = h; pthread_mutex_unlock(&L);
}
static void *LookThread(void *u) { (void)u; for(;;) { OsSleepMs(2000); Look(); } return NULL; }
void NetGetHere(NetHere *h) { HOLD(); *h = Here; LET(); }
void NetInit(void) {
    static int done;
    if(done) return;
    done = 1;
    OsLocal = OsOptionText("local") != NULL;
    Look();
    OsThread(LookThread, NULL);
}

/* ---- TCP ---- */
static int Sock(int type, int tcp) {
    int s = socket(AF_INET, type | SOCK_NONBLOCK | SOCK_CLOEXEC, 0), yes = 1;
    if(s >= 0 && tcp) setsockopt(s, IPPROTO_TCP, TCP_NODELAY, &yes, sizeof(yes));   /* (what is written is put together before it is sent) */
    return s;
}
static int Why(int e) { return e == EADDRINUSE ? NET_INUSE : e == EACCES || e == EPERM ? NET_DENIED : e == EAGAIN ? NET_WAIT : NET_FAIL; }
NetS NetTcpConnect(uint32_t ip, int port, int *err) {
    int s = Sock(SOCK_STREAM, 1); struct sockaddr_in a = Addr(ip, port);
    if(s < 0) { *err = NET_FAIL; return NET_NONE; }
    if(connect(s, (void *)&a, sizeof(a)) && errno != EINPROGRESS && errno != ECONNREFUSED) { *err = NET_FAIL; close(s); return NET_NONE; }        /* (a refusal is told by NetTcpState) */
    return s;
}
int NetTcpState(NetS s) {
    struct pollfd p = {(int)s, POLLOUT, 0}; int v = 0; socklen_t n = sizeof(v);
    if(poll(&p, 1, 0) <= 0) return 0;
    getsockopt((int)s, SOL_SOCKET, SO_ERROR, &v, &n);
    if(!v && !(p.revents & (POLLERR | POLLHUP))) return 1;
    return v == ETIMEDOUT || v == EHOSTUNREACH || v == ENETUNREACH ? NET_TIMEOUT : NET_LOST;
}
NetS NetTcpListen(int port, int backlog, int *err) {
    int s = Sock(SOCK_STREAM, 0), yes = 1; struct sockaddr_in a = Addr(OsLocal ? htonl(INADDR_LOOPBACK) : INADDR_ANY, port);
    if(s < 0) { *err = NET_FAIL; return NET_NONE; }
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));          /* (on Linux: a port whose last connections are still ending; never another program's) */
    if(bind(s, (void *)&a, sizeof(a)) || listen(s, backlog < 8 ? 8 : backlog)) { *err = Why(errno); close(s); return NET_NONE; }
    return s;
}
NetS NetTcpAccept(NetS l, uint32_t *ip, int *port) {
    struct sockaddr_in a; socklen_t n = sizeof(a); int yes = 1, s = accept4((int)l, (void *)&a, &n, SOCK_NONBLOCK | SOCK_CLOEXEC);
    if(s < 0) return NET_NONE;
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, &yes, sizeof(yes));
    *ip = a.sin_addr.s_addr; *port = ntohs(a.sin_port);
    return s;
}
int NetSend(NetS s, const void *p, int n) { ssize_t r = send((int)s, p, n, MSG_NOSIGNAL); return r >= 0 ? (int)r : errno == EAGAIN || errno == EINTR ? 0 : NET_LOST; }
int NetRecv(NetS s, void *p, int n) { ssize_t r = recv((int)s, p, n, 0); return r >= 0 ? (int)r : errno == EAGAIN || errno == EINTR ? NET_WAIT : NET_LOST; }
void NetEnd(NetS s) { shutdown((int)s, SHUT_WR); }
void NetClose(NetS s, int reset) {
    struct linger g = {1, 0};
    if(reset) setsockopt((int)s, SOL_SOCKET, SO_LINGER, &g, sizeof(g));
    close((int)s);
}
int NetPort(NetS s) { struct sockaddr_in a; socklen_t n = sizeof(a); return getsockname((int)s, (void *)&a, &n) ? 0 : ntohs(a.sin_port); }

/* ---- UDP ---- */
NetS NetUdp(int port, int *err) {
    int s = Sock(SOCK_DGRAM, 0), yes = 1; struct sockaddr_in a = Addr(OsLocal && port ? htonl(INADDR_LOOPBACK) : INADDR_ANY, port);
    if(s < 0) { *err = NET_FAIL; return NET_NONE; }
    setsockopt(s, SOL_SOCKET, SO_BROADCAST, &yes, sizeof(yes));
    if(bind(s, (void *)&a, sizeof(a))) { *err = Why(errno); close(s); return NET_NONE; }
    return s;
}
int NetSendTo(NetS s, const void *p, int n, uint32_t ip, int port) {
    struct sockaddr_in a = Addr(ip, port);
    return sendto((int)s, p, n, MSG_NOSIGNAL, (void *)&a, sizeof(a)) == n ? n : NET_FAIL;
}
int NetRecvFrom(NetS s, void *p, int n, uint32_t *ip, int *port) {
    struct sockaddr_in a; socklen_t l = sizeof(a); ssize_t r = recvfrom((int)s, p, n, 0, (void *)&a, &l);
    if(r < 0) return NET_WAIT;
    *ip = a.sin_addr.s_addr; *port = ntohs(a.sin_port);
    return (int)r;
}

/* ---- names ---- */
#define TAKE(s) __sync_bool_compare_and_swap(&(s), 0, 1)
typedef struct { volatile int state; uint32_t era, ip; char name[256]; } Name;    /* state: 0 free, 1 being asked, 2 found, 3 not */
static Name Names[NET_NAMES];
static void *NameThread(void *u) {
    Name *q = u; struct addrinfo hint = {.ai_family = AF_INET, .ai_socktype = SOCK_STREAM}, *r = NULL; uint32_t ip = 0, era = q->era; char name[256];
    strcpy(name, q->name);
    if(!getaddrinfo(name, NULL, &hint, &r) && r) ip = ((struct sockaddr_in *)r->ai_addr)->sin_addr.s_addr;
    if(r) freeaddrinfo(r);
    pthread_mutex_lock(&L);
    if(era == Era) { q->ip = ip; q->state = ip ? 2 : 3; } else q->state = 0;
    pthread_mutex_unlock(&L);
    OsTickWake();
    return NULL;
}
int NetName(const char *name) {
    if(strlen(name) > 255) return -1;
    for(int k = 0; k < NET_NAMES; k++) if(TAKE(Names[k].state)) {
        strcpy(Names[k].name, name); Names[k].era = Era;
        OsThread(NameThread, &Names[k]);
        return k;
    }
    return -1;
}
int NetNameDone(int k, uint32_t *ip) {
    int s = Names[k].state;
    if(s < 2) return 0;
    ORDER();
    *ip = Names[k].ip; Names[k].state = 0;
    return s == 2 ? 1 : -1;
}

/* ---- ping: the socket that Linux has for it without being root; where that is not allowed, the ping program ---- */
typedef struct { volatile int state; uint32_t era, ip, from; int n, ms, got; uint8_t data[1500]; } Ping;
static Ping Pings[NET_PINGS];
static uint16_t Sum(const uint8_t *p, int n) { uint32_t s = 0; for(int i = 0; i < n; i++) s += i & 1 ? p[i] : p[i] << 8; while(s >> 16) s = (s & 0xFFFF) + (s >> 16); return htons(~s); }
static void *PingThread(void *u) {
    Ping *q = u; uint8_t b[1600] = {0}; uint32_t era = q->era, from = 0; int got = -1, s = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, IPPROTO_ICMP);
    struct icmphdr *h = (void *)b; struct sockaddr_in a = Addr(q->ip, 0); uint64_t end = OsMicros() + q->ms * 1000ull, now;
    if(s >= 0) {
        h->type = ICMP_ECHO; h->un.echo.sequence = htons(1); memcpy(b + 8, q->data, q->n); h->checksum = Sum(b, q->n + 8);
        if(sendto(s, b, q->n + 8, 0, (void *)&a, sizeof(a)) > 0) while((now = OsMicros()) < end) {
            struct pollfd p = {s, POLLIN, 0}; socklen_t l = sizeof(a);
            if(poll(&p, 1, (int)((end - now) / 1000) + 1) <= 0) break;
            ssize_t r = recvfrom(s, b, sizeof(b), 0, (void *)&a, &l);
            if(r >= 8 && h->type == ICMP_ECHOREPLY) { got = (int)r - 8; from = a.sin_addr.s_addr; break; }
            if(r < 0 && errno != EINTR && errno != EAGAIN) break;
        }
        close(s);
    } else {
        char c[160], w[INET_ADDRSTRLEN]; inet_ntop(AF_INET, &q->ip, w, sizeof(w));
        snprintf(c, sizeof(c), "ping -n -q -c 1 -W %d -s %d %s", q->ms < 1000 ? 1 : (q->ms + 999) / 1000, q->n, w);
        OsRun *r = OsRunStart(c, "/", 1);
        if(r) { char t[256]; while(OsRunRead(r, t, sizeof(t)) >= 0) OsSleepMs(5); if(OsRunEnd(r, 0) == 0) { got = q->n; from = q->ip; memcpy(b + 8, q->data, q->n); } }
    }
    pthread_mutex_lock(&L);
    if(era == Era) { if(got > 1500) got = 1500; if(got > 0) memcpy(q->data, b + 8, got); q->got = got; q->from = from; q->state = 2; } else q->state = 0;
    pthread_mutex_unlock(&L);
    OsTickWake();
    return NULL;
}
int NetPing(uint32_t ip, const void *data, int n, int ms) {
    if(n > 1500) return -1;
    for(int k = 0; k < NET_PINGS; k++) if(TAKE(Pings[k].state)) {
        Ping *q = &Pings[k];
        q->ip = ip; q->n = n; q->ms = ms; q->era = Era; memcpy(q->data, data, n);
        OsThread(PingThread, q);
        return k;
    }
    return -1;
}
int NetPingDone(int k, void *data, int max, uint32_t *ip) {
    Ping *q = &Pings[k]; int n;
    if(q->state != 2) return 0;
    ORDER(); n = q->got;                        /* (not before: it may come between the two) */
    if(n > max) n = max;
    if(n > 0) memcpy(data, q->data, n);
    *ip = q->from; q->state = 0;
    return n;
}

/* ---- the Wi-Fi networks this computer can hear: from NetworkManager, by its own program ---- */
static NetWifi Found[200]; static int FoundN, FoundAt; static volatile int ScanState;     /* 0 none, 1 going on, 2 done, 3 refused, 4 the Wi-Fi is off */
static char *Field(char **p) {                  /* nmcli -t: fields parted by :, one within a field has a \ before it */
    char *s = *p, *d = s, *r = s;
    while(*s && *s != ':') { if(*s == '\\' && s[1]) s++; *d++ = *s++; }
    *p = *s ? s + 1 : s; *d = 0;
    return r;
}
static void *ScanThread(void *u) {
    uint32_t era = (uint32_t)(uintptr_t)u; int n = 0, state = 3, len = 0, r; static NetWifi f[200]; static char t[60000];
    OsRun *q = OsRunStart("LC_ALL=C nmcli -t radio wifi; LC_ALL=C exec nmcli -t -f BSSID,CHAN,SIGNAL,SECURITY,SSID device wifi list --rescan yes", "/", 1);
    if(q) {
        while((r = OsRunRead(q, t + len, sizeof(t) - 1 - len > 4096 ? 4096 : sizeof(t) - 1 - len)) >= 0) { len += r; if(!r) OsSleepMs(20); if(len >= (int)sizeof(t) - 1) break; }
        t[len] = 0;
        if(OsRunEnd(q, 0) == 0) state = !strncmp(t, "disabled", 8) ? 4 : 2;
        for(char *l = strchr(t, '\n'); l && *++l && n < 200; l = strchr(l, '\n')) {
            char *e = strchr(l, '\n'), *p = l, *w; NetWifi *x = &f[n]; if(e) *e = 0;
            memset(x, 0, sizeof(*x));
            if(sscanf(Field(&p), "%hhx:%hhx:%hhx:%hhx:%hhx:%hhx", &x->bssid[0], &x->bssid[1], &x->bssid[2], &x->bssid[3], &x->bssid[4], &x->bssid[5]) == 6) n++;
            x->channel = atoi(Field(&p)); x->rssi = atoi(Field(&p)) / 2 - 100; w = Field(&p);
            x->sec = (strstr(w, "WEP") || strstr(w, "WPA") ? 1 : 0) | (strstr(w, "WPA1") ? 2 : 0) | (strstr(w, "WPA2") || strstr(w, "WPA3") ? 4 : 0);
            snprintf(x->ssid, sizeof(x->ssid), "%s", p);
            if(e) { *e = '\n'; l = e; } else break;
        }
    }
    pthread_mutex_lock(&L);
    if(era == Era) { memcpy(Found, f, sizeof(NetWifi) * n); FoundN = n; ScanState = state; } else ScanState = 0;
    pthread_mutex_unlock(&L);
    return NULL;
}
int NetScan(void) {
    struct if_nameindex *i = if_nameindex(); int here = 0;
    for(int k = 0; i && i[k].if_name; k++) { char p[100]; snprintf(p, sizeof(p), "/sys/class/net/%.40s/wireless", i[k].if_name); if(!access(p, F_OK)) here = 1; }
    if(i) if_freenameindex(i);
    if(!here) return -1;
    if(ScanState == 1) return 0;
    FoundAt = FoundN = 0; ScanState = 1;
    OsThread(ScanThread, (void *)(uintptr_t)Era);
    return 0;
}
int NetScanGet(NetWifi *w) {
    if(ScanState == 1) return 0;
    ORDER();
    if(ScanState >= 3) { int r = 1 - ScanState; ScanState = 0; return r; }
    if(ScanState == 0 || FoundAt >= FoundN) { ScanState = 0; return -1; }
    *w = Found[FoundAt++];
    return 1;
}
uint32_t NetRandom(void) { uint32_t r; OsRandom(&r, sizeof(r)); return r; }
void NetReset(void) {
    HOLD();
    Era++;
    for(int k = 0; k < NET_NAMES; k++) if(Names[k].state >= 2) Names[k].state = 0;
    for(int k = 0; k < NET_PINGS; k++) if(Pings[k].state >= 2) Pings[k].state = 0;
    if(ScanState >= 2) ScanState = 0;
    LET();
}
