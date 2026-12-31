/* The network from Windows (os_net.h). Only DLLs that every Windows has: ws2_32 is linked, iphlpapi and bcrypt come by os_dll.c,
   wlanapi is loaded if it is there. */
#define _WIN32_WINNT 0x0A00
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <icmpapi.h>
#include <wlanapi.h>
#include <bcrypt.h>
#include <stdlib.h>
#include <string.h>
#include "os.h"
#include "os_net.h"

extern void OsTickWake(void);
static CRITICAL_SECTION L;
int OsLocal;                                    /* -local: the servers answer this PC alone (the tests: the firewall is not asked) */
static volatile LONG Era;                       /* a reset's: an answer from before it is dropped */

/* ---- this PC's addresses, looked at every 2 s ---- */
static NetHere Here;
static void Look(void) {
    static BYTE stat[16384];
    IP_ADAPTER_ADDRESSES *a = (void *)stat, *x; ULONG n = sizeof(stat), best = 0;
    NetHere h = {0}; struct sockaddr_in to = {0};
    DWORD r = GetAdaptersAddresses(AF_INET, GAA_FLAG_INCLUDE_GATEWAYS | GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST, NULL, a, &n);
    if(r == ERROR_BUFFER_OVERFLOW && (a = malloc(n)) != NULL) r = GetAdaptersAddresses(AF_INET, GAA_FLAG_INCLUDE_GATEWAYS, NULL, a, &n);
    if(r != NO_ERROR || !a) { if(a && (void *)a != (void *)stat) free(a); return; }
    to.sin_family = AF_INET; to.sin_addr.s_addr = htonl(0x08080808);    /* (the way out: nothing is sent) */
    if(GetBestInterfaceEx((struct sockaddr *)&to, &best) != NO_ERROR) best = 0;
    for(int pass = 0; pass < 3 && !h.up; pass++)                        /* the way out, any with a gateway, any at all */
        for(x = a; x; x = x->Next) {
            if(x->OperStatus != IfOperStatusUp || x->IfType == IF_TYPE_SOFTWARE_LOOPBACK || !x->FirstUnicastAddress) continue;
            if(pass == 0 ? x->IfIndex != best : pass == 1 ? !x->FirstGatewayAddress : 0) continue;
            h.up = 1;
            h.ip = ((struct sockaddr_in *)x->FirstUnicastAddress->Address.lpSockaddr)->sin_addr.s_addr;
            ULONG m = 0; ConvertLengthToIpv4Mask(x->FirstUnicastAddress->OnLinkPrefixLength, &m); h.mask = m;
            if(x->FirstGatewayAddress) h.gw = ((struct sockaddr_in *)x->FirstGatewayAddress->Address.lpSockaddr)->sin_addr.s_addr;
            if(x->FirstDnsServerAddress) h.dns = ((struct sockaddr_in *)x->FirstDnsServerAddress->Address.lpSockaddr)->sin_addr.s_addr;
            if(x->PhysicalAddressLength == 6) memcpy(h.mac, x->PhysicalAddress, 6);
            break;
        }
    if((void *)a != (void *)stat) free(a);
    if(OsLocal) { h.up = 1; h.ip = htonl(INADDR_LOOPBACK); h.mask = htonl(0xFF000000); }
    EnterCriticalSection(&L); Here = h; LeaveCriticalSection(&L);
}
static DWORD WINAPI LookThread(void *u) { (void)u; for(;;) { Look(); Sleep(2000); } return 0; }
void NetGetHere(NetHere *h) { EnterCriticalSection(&L); *h = Here; LeaveCriticalSection(&L); }

static void Go(LPTHREAD_START_ROUTINE f, void *u) { HANDLE h = CreateThread(NULL, 0, f, u, 0, NULL); if(h) CloseHandle(h); }
void NetInit(void) {
    static int done; WSADATA w;
    if(done) return;
    done = 1;
    InitializeCriticalSection(&L);
    WSAStartup(MAKEWORD(2, 2), &w);
    OsLocal = OsOptionText("local") != NULL;
    Look();
    Go(LookThread, NULL);
}

/* ---- TCP ---- */
static struct sockaddr_in Addr(uint32_t ip, int port) {
    struct sockaddr_in a = {0};
    a.sin_family = AF_INET; a.sin_addr.s_addr = ip; a.sin_port = htons((u_short)port);
    return a;
}
static void Ready(SOCKET s, int tcp) {
    u_long on = 1; BOOL yes = TRUE;
    ioctlsocket(s, FIONBIO, &on);
    if(tcp) setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (char *)&yes, sizeof(yes));   /* (what is written is put together before it is sent) */
}
static int Why(int e) { return e == WSAEADDRINUSE || e == WSAEACCES ? NET_INUSE : e == WSAEWOULDBLOCK ? NET_WAIT : NET_FAIL; }
NetS NetTcpConnect(uint32_t ip, int port, int *err) {
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP); struct sockaddr_in a = Addr(ip, port);
    if(s == INVALID_SOCKET) { *err = NET_FAIL; return NET_NONE; }
    Ready(s, 1);
    if(connect(s, (void *)&a, sizeof(a)) && WSAGetLastError() != WSAEWOULDBLOCK) { *err = NET_FAIL; closesocket(s); return NET_NONE; }
    return s;
}
int NetTcpState(NetS s) {
    fd_set w, e; struct timeval t = {0, 0}; int v = 0, n = sizeof(v);
    FD_ZERO(&w); FD_ZERO(&e); FD_SET(s, &w); FD_SET(s, &e);
    if(select(0, NULL, &w, &e, &t) <= 0) return 0;
    if(!FD_ISSET(s, &e)) return 1;
    getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&v, &n);
    return v == WSAECONNREFUSED || v == WSAECONNRESET ? NET_LOST : NET_TIMEOUT;
}
NetS NetTcpListen(int port, int backlog, int *err) {
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP); struct sockaddr_in a = Addr(OsLocal ? htonl(INADDR_LOOPBACK) : INADDR_ANY, port); BOOL yes = TRUE;
    if(s == INVALID_SOCKET) { *err = NET_FAIL; return NET_NONE; }
    setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (char *)&yes, sizeof(yes));    /* (never another program's port) */
    Ready(s, 0);
    if(bind(s, (void *)&a, sizeof(a)) || listen(s, backlog < 8 ? 8 : backlog)) { *err = Why(WSAGetLastError()); closesocket(s); return NET_NONE; }
    return s;
}
NetS NetTcpAccept(NetS l, uint32_t *ip, int *port) {
    struct sockaddr_in a; int n = sizeof(a);
    SOCKET s = accept(l, (void *)&a, &n);
    if(s == INVALID_SOCKET) return NET_NONE;
    Ready(s, 1);
    *ip = a.sin_addr.s_addr; *port = ntohs(a.sin_port);
    return s;
}
int NetSend(NetS s, const void *p, int n) {
    int r = send(s, p, n, 0);
    return r >= 0 ? r : WSAGetLastError() == WSAEWOULDBLOCK ? 0 : NET_LOST;
}
int NetRecv(NetS s, void *p, int n) {
    int r = recv(s, p, n, 0);
    return r >= 0 ? r : WSAGetLastError() == WSAEWOULDBLOCK ? NET_WAIT : NET_LOST;
}
void NetEnd(NetS s) { shutdown(s, SD_SEND); }
void NetClose(NetS s, int reset) {
    struct linger g = {1, 0};
    if(reset) setsockopt(s, SOL_SOCKET, SO_LINGER, (char *)&g, sizeof(g));
    closesocket(s);
}
int NetPort(NetS s) { struct sockaddr_in a; int n = sizeof(a); return getsockname(s, (void *)&a, &n) ? 0 : ntohs(a.sin_port); }

/* ---- UDP ---- */
#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)
#endif
NetS NetUdp(int port, int *err) {
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP); struct sockaddr_in a = Addr(OsLocal && port ? htonl(INADDR_LOOPBACK) : INADDR_ANY, port); BOOL yes = TRUE, no = FALSE; DWORD n;
    if(s == INVALID_SOCKET) { *err = NET_FAIL; return NET_NONE; }
    if(port) setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (char *)&yes, sizeof(yes));
    setsockopt(s, SOL_SOCKET, SO_BROADCAST, (char *)&yes, sizeof(yes));
    WSAIoctl(s, SIO_UDP_CONNRESET, &no, sizeof(no), NULL, 0, &n, NULL, NULL);     /* (nobody at the port it sent to is no error here) */
    Ready(s, 0);
    if(bind(s, (void *)&a, sizeof(a))) { *err = Why(WSAGetLastError()); closesocket(s); return NET_NONE; }
    return s;
}
int NetSendTo(NetS s, const void *p, int n, uint32_t ip, int port) {
    struct sockaddr_in a = Addr(ip, port);
    return sendto(s, p, n, 0, (void *)&a, sizeof(a)) == n ? n : NET_FAIL;
}
int NetRecvFrom(NetS s, void *p, int n, uint32_t *ip, int *port) {
    struct sockaddr_in a; int l = sizeof(a), r = recvfrom(s, p, n, 0, (void *)&a, &l);
    if(r < 0) return NET_WAIT;
    *ip = a.sin_addr.s_addr; *port = ntohs(a.sin_port);
    return r;
}

/* ---- names ---- */
typedef struct { volatile LONG state; LONG era; uint32_t ip; char name[256]; } Name;    /* state: 0 free, 1 being asked, 2 found, 3 not */
static Name Names[NET_NAMES];
static DWORD WINAPI NameThread(void *u) {
    Name *q = u; struct addrinfo hint = {0}, *r = NULL; uint32_t ip = 0;
    LONG era = q->era; char name[256];
    strcpy(name, q->name);
    hint.ai_family = AF_INET; hint.ai_socktype = SOCK_STREAM;
    if(!getaddrinfo(name, NULL, &hint, &r) && r) ip = ((struct sockaddr_in *)r->ai_addr)->sin_addr.s_addr;
    if(r) freeaddrinfo(r);
    EnterCriticalSection(&L);
    if(era == Era) { q->ip = ip; q->state = ip ? 2 : 3; } else q->state = 0;
    LeaveCriticalSection(&L);
    OsTickWake();
    return 0;
}
int NetName(const char *name) {
    if(strlen(name) > 255) return -1;
    for(int k = 0; k < NET_NAMES; k++) if(InterlockedCompareExchange(&Names[k].state, 1, 0) == 0) {
        strcpy(Names[k].name, name); Names[k].era = Era;
        Go(NameThread, &Names[k]);
        return k;
    }
    return -1;
}
int NetNameDone(int k, uint32_t *ip) {
    LONG s = Names[k].state;
    if(s < 2) return 0;
    *ip = Names[k].ip; Names[k].state = 0;
    return s == 2 ? 1 : -1;
}

/* ---- ping: Windows' own call for it, as a raw socket would need an administrator ---- */
typedef struct { volatile LONG state; LONG era; uint32_t ip, from; int n, ms, got; BYTE data[1500]; } Ping;
static Ping Pings[NET_PINGS];
static DWORD WINAPI PingThread(void *u) {
    Ping *q = u; BYTE ans[sizeof(ICMP_ECHO_REPLY) + 1500 + 64]; LONG era = q->era; int got = -1; uint32_t from = 0;
    HANDLE h = IcmpCreateFile();
    if(h != INVALID_HANDLE_VALUE) {
        DWORD r = IcmpSendEcho(h, q->ip, q->data, (WORD)q->n, NULL, ans, sizeof(ans), q->ms);
        ICMP_ECHO_REPLY *e = (void *)ans;
        if(r && e->Status == IP_SUCCESS) { got = e->DataSize; if(got > 1500) got = 1500; from = e->Address; }
        IcmpCloseHandle(h);
        EnterCriticalSection(&L);
        if(era == Era) { if(got > 0) memcpy(q->data, ((ICMP_ECHO_REPLY *)ans)->Data, got); q->got = got; q->from = from; q->state = 2; } else q->state = 0;
        LeaveCriticalSection(&L);
    } else q->state = 0;
    OsTickWake();
    return 0;
}
int NetPing(uint32_t ip, const void *data, int n, int ms) {
    if(n > 1500) return -1;
    for(int k = 0; k < NET_PINGS; k++) if(InterlockedCompareExchange(&Pings[k].state, 1, 0) == 0) {
        Ping *q = &Pings[k];
        q->ip = ip; q->n = n; q->ms = ms; q->era = Era; memcpy(q->data, data, n);
        Go(PingThread, q);
        return k;
    }
    return -1;
}
int NetPingDone(int k, void *data, int max, uint32_t *ip) {
    Ping *q = &Pings[k]; int n;
    if(q->state != 2) return 0;
    n = q->got;                                 /* (not before: it may come between the two) */
    if(n > max) n = max;
    if(n > 0) memcpy(data, q->data, n);
    *ip = q->from; q->state = 0;
    return n;
}

/* ---- the Wi-Fi networks Windows can hear ---- */
static NetWifi Found[200]; static int FoundN, FoundAt; static volatile LONG ScanState;     /* 0 none, 1 going on, 2 done, 3 refused, 4 the Wi-Fi is off */
static struct {
    DWORD (WINAPI *Open)(DWORD, PVOID, PDWORD, PHANDLE); DWORD (WINAPI *Close)(HANDLE, PVOID);
    DWORD (WINAPI *Enum)(HANDLE, PVOID, PWLAN_INTERFACE_INFO_LIST *); DWORD (WINAPI *Scan)(HANDLE, const GUID *, const DOT11_SSID *, const WLAN_RAW_DATA *, PVOID);
    DWORD (WINAPI *List)(HANDLE, const GUID *, const DOT11_SSID *, DOT11_BSS_TYPE, BOOL, PVOID, PWLAN_BSS_LIST *); VOID (WINAPI *Free)(PVOID);
} W;
static int Channel(ULONG khz) {
    int m = khz / 1000;
    return m == 2484 ? 14 : m < 2484 ? (m - 2407) / 5 : m >= 5955 ? (m - 5950) / 5 : (m - 5000) / 5;
}
static int Security(const WLAN_BSS_ENTRY *b) {                  /* the radio chip's bits: 1 a key, 2 WPA, 4 WPA2 or later */
    const BYTE *p = (const BYTE *)b + b->ulIeOffset, *e = p + b->ulIeSize; int s = b->usCapabilityInformation & 0x10 ? 1 : 0;
    for(; p + 2 <= e && p + 2 + p[1] <= e; p += 2 + p[1]) {
        if(p[0] == 48) s |= 4;
        else if(p[0] == 221 && p[1] >= 4 && !memcmp(p + 2, "\x00\x50\xF2\x01", 4)) s |= 2;
    }
    return s;
}
static DWORD WINAPI ScanThread(void *u) {
    HANDLE h; DWORD ver, r = 1; WLAN_INTERFACE_INFO_LIST *il = NULL; int n = 0; LONG era = (LONG)(intptr_t)u;
    static NetWifi f[200];
    if(!W.Open(2, NULL, &ver, &h)) {
        if(!W.Enum(h, NULL, &il)) {
            for(DWORD i = 0; i < il->dwNumberOfItems; i++) W.Scan(h, &il->InterfaceInfo[i].InterfaceGuid, NULL, NULL, NULL);
            Sleep(4000);                                        /* (Microsoft's figure for a scan) */
            for(DWORD i = 0; i < il->dwNumberOfItems; i++) {
                WLAN_BSS_LIST *bl = NULL;
                DWORD q = W.List(h, &il->InterfaceInfo[i].InterfaceGuid, NULL, dot11_BSS_type_any, FALSE, NULL, &bl);
                if(q) { OsLog("Wi-Fi list: error %lu", q); if(q == 0x80342002u) r = 2; else if(q != ERROR_ACCESS_DENIED && r == 1) r = 0; continue; }
                r = 0;
                for(DWORD k = 0; k < bl->dwNumberOfItems && n < 200; k++) {
                    WLAN_BSS_ENTRY *b = &bl->wlanBssEntries[k]; NetWifi *w = &f[n++];
                    memset(w, 0, sizeof(*w));
                    memcpy(w->bssid, b->dot11Bssid, 6);
                    memcpy(w->ssid, b->dot11Ssid.ucSSID, b->dot11Ssid.uSSIDLength > 32 ? 32 : b->dot11Ssid.uSSIDLength);
                    w->channel = Channel(b->ulChCenterFrequency); w->rssi = b->lRssi; w->sec = Security(b);
                }
                W.Free(bl);
            }
            W.Free(il);
        }
        W.Close(h, NULL);
    }
    EnterCriticalSection(&L);
    if(era == Era) { memcpy(Found, f, sizeof(NetWifi) * n); FoundN = n; ScanState = r + 2; } else ScanState = 0;
    LeaveCriticalSection(&L);
    return 0;
}
int NetScan(void) {
    HMODULE m; HANDLE h; DWORD ver; WLAN_INTERFACE_INFO_LIST *il = NULL; int here = 0;
    if(!W.Open) {
        if(!(m = LoadLibraryExW(L"wlanapi.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32))) return -1;
#define GET(f, n) *(FARPROC *)&W.f = GetProcAddress(m, n)
        GET(Close, "WlanCloseHandle"); GET(Enum, "WlanEnumInterfaces"); GET(Scan, "WlanScan"); GET(List, "WlanGetNetworkBssList"); GET(Free, "WlanFreeMemory"); GET(Open, "WlanOpenHandle");
        if(!W.Open || !W.List) { W.Open = NULL; return -1; }
    }
    if(W.Open(2, NULL, &ver, &h)) return -1;
    if(!W.Enum(h, NULL, &il)) { here = il->dwNumberOfItems > 0; W.Free(il); }
    W.Close(h, NULL);
    if(!here) return -1;
    if(ScanState == 1) return 0;
    FoundAt = FoundN = 0; ScanState = 1;
    Go(ScanThread, (void *)(intptr_t)Era);
    return 0;
}
int NetScanGet(NetWifi *w) {
    if(ScanState == 1) return 0;
    if(ScanState >= 3) { int r = 1 - ScanState; ScanState = 0; return r; }
    if(ScanState == 0 || FoundAt >= FoundN) { ScanState = 0; return -1; }
    *w = Found[FoundAt++];
    return 1;
}

uint32_t NetRandom(void) { uint32_t r = 0; BCryptGenRandom(NULL, (PUCHAR)&r, sizeof(r), BCRYPT_USE_SYSTEM_PREFERRED_RNG); return r; }

void NetReset(void) {
    EnterCriticalSection(&L);
    InterlockedIncrement(&Era);
    for(int k = 0; k < NET_NAMES; k++) if(Names[k].state >= 2) Names[k].state = 0;
    for(int k = 0; k < NET_PINGS; k++) if(Pings[k].state >= 2) Pings[k].state = 0;
    if(ScanState >= 2) ScanState = 0;
    LeaveCriticalSection(&L);
}

uint32_t OsMachine(int k) {
    static uint32_t h[3]; char g[64] = {0}; DWORD n = sizeof(g);
    if(!h[0]) {
        RegGetValueA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Cryptography", "MachineGuid", RRF_RT_REG_SZ | RRF_SUBKEY_WOW6464KEY, NULL, g, &n);
        for(int j = 0; j < 3; j++) { uint32_t v = 2166136261u + j * 0x9E3779B9u; for(char *p = g; *p; p++) v = (v ^ (uint8_t)*p) * 16777619u; h[j] = v ^ v >> 15; }
    }
    return h[k];
}
