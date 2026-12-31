/* lwIP's tcp_, udp_, raw_, dns_ and netif calls, and the Wi-Fi chip's, on Windows' sockets (os_net.c), for the WEB
   commands (core/Src/net), which are the firmware's own. As the CMM2's USB Wi-Fi adapter has them (its
   Src/net/USBWiFi_cmm2.c): lwIP's own buffers (pbuf), heap, timers and altcp work on top unchanged, and so do the firmware's
   MQTT, TFTP and TLS (mbedTLS). Nothing here waits: all of it is done in cyw43_arch_poll(), on the interpreter's thread,
   and the commands' callbacks run from there. */
#include "MMBasic_Includes.h"
#include "Hardware_Includes.h"
#include "Loader.h"
#include "pico/cyw43_arch.h"
#include "lwip/tcp.h"
#include "lwip/udp.h"
#include "lwip/raw.h"
#include "lwip/dns.h"
#include "lwip/dhcp.h"
#include "lwip/icmp.h"
#include "lwip/memp.h"
#include "lwip/timeouts.h"
#include "lwip/sys.h"
#include "NetBlock.h"
#include "os.h"
#include "os_net.h"

extern volatile int WebInCallback;
cyw43_t cyw43_state;
uint8_t *NetBlock;
struct netif *netif_list, *netif_default;
static int Moved;                               /* something came or went in the last poll */

uint32_t sys_now(void) { return (uint32_t)(MicrosNow() / 1000); }
uint32_t cyw43_hal_ticks_us(void) { return (uint32_t)MicrosNow(); }
uint32_t cyw43_hal_ticks_ms(void) { return sys_now(); }
uint32_t cyw43_cmm2_rand(void) { return NetRandom(); }

/* lwIP's own timers are for the parts of it that are not here */
struct tcp_pcb *tcp_active_pcbs, *tcp_tw_pcbs;
void tcp_tmr(void) {}
void ip_reass_tmr(void) {}
void etharp_tmr(void) {}
void tcp_free_ooseq(struct tcp_pcb *p) { (void)p; }
sys_prot_t sys_arch_protect(void) { return 0; }      /* (one thread: nothing to protect) */
void sys_arch_unprotect(sys_prot_t p) { (void)p; }
void dhcp_coarse_tmr(void) {}
void dhcp_fine_tmr(void) {}
void dns_tmr(void) {}

/* ---- TCP ---- */
#define OUTSZ 65536u                            /* what is written waits here until Windows takes it */
#define ROOM 58400u                             /* (a tcp_pcb's snd_buf holds 65,535 at most) */
typedef struct {
    struct tcp_pcb pcb;                         /* (first: the pointer the commands hold is this) */
    uint32_t id;                                /* 0: free; else a number of its own, for "is it still the same one" */
    NetS s;
    uint8_t listening, fin, closing, ended;
    uint32_t in, out, credit;                   /* the ring: written up to in, sent up to out; sent and not yet said */
    int unread;                                 /* given to the program and not yet taken (tcp_recved) */
    tcp_accept_fn accept;
    uint32_t poll_ms, close_ms;
} Tcp;
#define TCPS 64
static Tcp T[TCPS]; static uint8_t Ring[TCPS][OUTSZ]; static uint32_t NextId;

static void Drop(Tcp *t, int reset) {
    if(t->s != NET_NONE) NetClose(t->s, reset);
    if(t->pcb.refused_data) pbuf_free(t->pcb.refused_data);
    memset(t, 0, sizeof(*t));
}
static void Gone(Tcp *t, err_t err) {           /* as lwIP gives it: the pcb has been freed when the callback runs */
    tcp_err_fn f = t->pcb.errf; void *arg = t->pcb.callback_arg;
    Drop(t, 1);
    if(f) f(arg, err);
}
struct tcp_pcb *tcp_new_ip_type(u8_t type) {
    (void)type;
    for(int i = 0; i < TCPS; i++) if(!T[i].id) {
        Tcp *t = &T[i];
        memset(t, 0, sizeof(*t));
        if(!(t->id = ++NextId)) t->id = ++NextId;
        t->s = NET_NONE;
        t->pcb.state = CLOSED; t->pcb.mss = TCP_MSS; t->pcb.prio = TCP_PRIO_NORMAL; t->pcb.pollinterval = 4;
        return &t->pcb;
    }
    return NULL;
}
struct tcp_pcb *tcp_new(void) { return tcp_new_ip_type(IPADDR_TYPE_V4); }
void tcp_arg(struct tcp_pcb *p, void *arg) { if(p) p->callback_arg = arg; }
void tcp_recv(struct tcp_pcb *p, tcp_recv_fn f) { if(p) p->recv = f; }
void tcp_sent(struct tcp_pcb *p, tcp_sent_fn f) { if(p) p->sent = f; }
void tcp_err(struct tcp_pcb *p, tcp_err_fn f) { if(p) p->errf = f; }
void tcp_poll(struct tcp_pcb *p, tcp_poll_fn f, u8_t interval) { if(p) { p->poll = f; p->pollinterval = interval; } }
void tcp_accept(struct tcp_pcb *p, tcp_accept_fn f) { if(p) ((Tcp *)p)->accept = f; }
void tcp_setprio(struct tcp_pcb *p, u8_t prio) { if(p) p->prio = prio; }
err_t tcp_bind(struct tcp_pcb *p, const ip_addr_t *ip, u16_t port) { (void)ip; p->local_port = port; return ERR_OK; }
struct tcp_pcb *tcp_listen_with_backlog_and_err(struct tcp_pcb *p, u8_t backlog, err_t *err) {
    Tcp *t = (Tcp *)p; int e = 0;
    t->s = NetTcpListen(p->local_port, backlog, &e);
    if(err) *err = t->s != NET_NONE ? ERR_OK : e == NET_INUSE ? ERR_USE : ERR_MEM;
    if(t->s == NET_NONE) return NULL;
    t->listening = 1; p->state = LISTEN;
    return p;
}
/* the firmware's own servers (web, telnet; and TFTP, below) then say no more than "Failed to create TCP server", as there no other
   program can have the port: here one can, and Linux keeps those below 1024 */
static void Refused(int port) {
    char s[120];
    sprintf(s, "Port %d cannot be opened: another program has it, or the system does not allow it\r\n", port);
    MMPrintString(s);
}
struct tcp_pcb *tcp_listen_with_backlog(struct tcp_pcb *p, u8_t backlog) {
    struct tcp_pcb *l = tcp_listen_with_backlog_and_err(p, backlog, NULL);
    if(!l) Refused(p->local_port);
    return l;
}
err_t tcp_connect(struct tcp_pcb *p, const ip_addr_t *ip, u16_t port, tcp_connected_fn connected) {
    Tcp *t = (Tcp *)p; int e;
    if((t->s = NetTcpConnect(ip4_addr_get_u32(ip_2_ip4(ip)), port, &e)) == NET_NONE) return ERR_RTE;
    ip_addr_copy(p->remote_ip, *ip);
    p->remote_port = port; p->connected = connected; p->state = SYN_SENT;
    return ERR_OK;
}
static int Flush(Tcp *t) {                      /* the ring to Windows: 0, or -1 with the connection gone */
    while(t->out != t->in) {
        uint32_t at = t->out % OUTSZ, n = t->in - t->out;
        if(n > OUTSZ - at) n = OUTSZ - at;
        int r = NetSend(t->s, Ring[t - T] + at, n);
        if(r < 0) return -1;
        if(!r) break;
        t->out += r; t->credit += r; Moved = 1;
    }
    return 0;
}
err_t tcp_write(struct tcp_pcb *p, const void *data, u16_t len, u8_t flags) {
    Tcp *t = (Tcp *)p; (void)flags;             /* (always copied) */
    if(p->state != ESTABLISHED && p->state != CLOSE_WAIT) return ERR_CONN;
    if(len > p->snd_buf) return ERR_MEM;
    uint32_t at = t->in % OUTSZ, n = len < OUTSZ - at ? len : OUTSZ - at;
    memcpy(Ring[t - T] + at, data, n);
    memcpy(Ring[t - T], (const uint8_t *)data + n, len - n);
    t->in += len; p->snd_buf -= len;
    return ERR_OK;
}
err_t tcp_output(struct tcp_pcb *p) { if(((Tcp *)p)->s != NET_NONE && p->state != SYN_SENT) Flush((Tcp *)p); return ERR_OK; }   /* (a lost connection: the poll says so) */
void tcp_recved(struct tcp_pcb *p, u16_t len) { Tcp *t = (Tcp *)p; t->unread = t->unread > len ? t->unread - len : 0; }
err_t tcp_close(struct tcp_pcb *p) {            /* what was written still goes, from the poll; nothing more is said of it */
    Tcp *t = (Tcp *)p;
    if(t->listening || t->s == NET_NONE || p->state == SYN_SENT) { Drop(t, 0); return ERR_OK; }
    if(p->refused_data) { pbuf_free(p->refused_data); p->refused_data = NULL; }
    p->recv = NULL; p->sent = NULL; p->errf = NULL; p->poll = NULL;
    t->closing = 1; t->close_ms = sys_now();
    Flush(t);
    return ERR_OK;
}
err_t tcp_shutdown(struct tcp_pcb *p, int rx, int tx) { (void)rx; return tx ? tcp_close(p) : ERR_OK; }
void tcp_abort(struct tcp_pcb *p) { Gone((Tcp *)p, ERR_ABRT); }
err_t tcp_tcp_get_tcp_addrinfo(struct tcp_pcb *p, int local, ip_addr_t *addr, u16_t *port) {
    if(addr) ip_addr_copy(*addr, local ? cyw43_state.netif[CYW43_ITF_STA].ip_addr : p->remote_ip);
    if(port) *port = local ? p->local_port : p->remote_port;
    return ERR_OK;
}
static int Give(Tcp *t, struct pbuf *p) {       /* to the program: 1 taken, 0 kept for later, -1 it has ended the connection */
    uint32_t id = t->id;
    err_t r = t->pcb.recv ? t->pcb.recv(t->pcb.callback_arg, &t->pcb, p, ERR_OK) : (pbuf_free(p), ERR_OK);
    if(r == ERR_ABRT || t->id != id || t->closing) return -1;
    if(r == ERR_OK) return 1;
    t->pcb.refused_data = p;
    return 0;
}
static void TcpRun(Tcp *t, uint32_t now) {
    uint32_t id = t->id; uint8_t b[TCP_MSS]; int n;
    if(t->listening) {
        uint32_t ip; int port; NetS s;
        while(t->id == id && (s = NetTcpAccept(t->s, &ip, &port)) != NET_NONE) {
            struct tcp_pcb *np = tcp_new(); Tcp *nt = (Tcp *)np;
            Moved = 1;
            if(!np || !t->accept) { NetClose(s, 1); if(np) Drop(nt, 0); continue; }
            uint32_t nid = nt->id;
            nt->s = s; nt->poll_ms = now;
            ip_addr_set_ip4_u32(&np->remote_ip, ip);
            np->remote_port = port; np->local_port = t->pcb.local_port;
            np->snd_buf = ROOM; np->state = ESTABLISHED;
            np->callback_arg = t->pcb.callback_arg;     /* (as lwIP: the listener's, until the program sets its own) */
            if(t->accept(t->pcb.callback_arg, np, ERR_OK) != ERR_OK && nt->id == nid && !nt->closing) tcp_abort(np);
        }
        return;
    }
    if(t->s == NET_NONE) return;
    if(t->closing) {                            /* the rest sent, "no more" said, then the other end's own, 2 s at most */
        if(Flush(t) || now - t->close_ms > 30000) { Drop(t, 1); return; }
        if(t->out != t->in) return;
        if(!t->ended) { NetEnd(t->s); t->ended = 1; t->close_ms = now; }
        while((n = NetRecv(t->s, b, sizeof(b))) > 0);
        if(n == 0 || n == NET_LOST || now - t->close_ms > 2000) Drop(t, 0);
        return;
    }
    if(t->pcb.state == SYN_SENT) {
        n = NetTcpState(t->s);
        if(!n) return;
        Moved = 1;
        if(n < 0) { Gone(t, n == NET_LOST ? ERR_RST : ERR_ABRT); return; }
        t->pcb.state = ESTABLISHED; t->pcb.local_port = NetPort(t->s); t->pcb.snd_buf = ROOM; t->poll_ms = now;
        if(t->pcb.connected && t->pcb.connected(t->pcb.callback_arg, &t->pcb, ERR_OK) != ERR_OK) return;
        if(t->id != id || t->closing) return;
    }
    if(Flush(t)) { Gone(t, ERR_RST); return; }
    while(t->credit) {
        u16_t c = t->credit > 32768 ? 32768 : t->credit;
        t->credit -= c; t->pcb.snd_buf += c;
        if(t->pcb.sent) t->pcb.sent(t->pcb.callback_arg, &t->pcb, c);
        if(t->id != id || t->closing) return;
    }
    if(t->pcb.refused_data) {
        struct pbuf *p = t->pcb.refused_data;
        t->pcb.refused_data = NULL;
        if(Give(t, p) != 1) return;
    }
    while(!t->fin && t->unread + TCP_MSS <= TCP_WND) {
        n = NetRecv(t->s, b, TCP_MSS);
        if(n == NET_WAIT) break;
        Moved = 1;
        if(n == NET_LOST) { Gone(t, ERR_RST); return; }
        if(n == 0) { t->fin = 1; break; }
        struct pbuf *p = pbuf_alloc(PBUF_RAW, n, PBUF_RAM);
        if(!p) { Gone(t, ERR_MEM); return; }
        pbuf_take(p, b, n);
        t->unread += n;
        if(Give(t, p) != 1) return;
    }
    if(t->fin == 1) {                           /* (said once) */
        t->fin = 2; t->pcb.state = CLOSE_WAIT;
        if(t->pcb.recv) t->pcb.recv(t->pcb.callback_arg, &t->pcb, NULL, ERR_OK);
        if(t->id != id || t->closing) return;
    }
    if(t->pcb.poll && now - t->poll_ms >= 500u * t->pcb.pollinterval) { t->poll_ms = now; t->pcb.poll(t->pcb.callback_arg, &t->pcb); }
}

/* ---- UDP ---- */
typedef struct { struct udp_pcb pcb; uint32_t id; NetS s; } Udp;
#define UDPS 32
static Udp U[UDPS];
struct udp_pcb *udp_new_ip_type(u8_t type) {
    (void)type;
    for(int i = 0; i < UDPS; i++) if(!U[i].id) {
        memset(&U[i], 0, sizeof(U[i]));
        if(!(U[i].id = ++NextId)) U[i].id = ++NextId;
        U[i].s = NET_NONE;
        return &U[i].pcb;
    }
    return NULL;
}
struct udp_pcb *udp_new(void) { return udp_new_ip_type(IPADDR_TYPE_V4); }
static err_t UdpOpen(Udp *u) {
    int e;
    if(u->s != NET_NONE) return ERR_OK;
    if((u->s = NetUdp(u->pcb.local_port, &e)) == NET_NONE) return e == NET_INUSE ? ERR_USE : ERR_MEM;
    u->pcb.local_port = NetPort(u->s);
    return ERR_OK;
}
err_t udp_bind(struct udp_pcb *p, const ip_addr_t *ip, u16_t port) {
    (void)ip; p->local_port = port;
    err_t e = UdpOpen((Udp *)p);
    if(e && port && (port == 69 || port == Option.UDP_PORT)) Refused(port);     /* (the firmware's TFTP and UDP servers) */
    return e;
}
err_t udp_connect(struct udp_pcb *p, const ip_addr_t *ip, u16_t port) { ip_addr_copy(p->remote_ip, *ip); p->remote_port = port; return ERR_OK; }
void udp_disconnect(struct udp_pcb *p) { ip_addr_set_any(0, &p->remote_ip); p->remote_port = 0; }
void udp_recv(struct udp_pcb *p, udp_recv_fn f, void *arg) { p->recv = f; p->recv_arg = arg; }
static uint8_t Big[65536];
err_t udp_sendto(struct udp_pcb *p, struct pbuf *b, const ip_addr_t *ip, u16_t port) {
    Udp *u = (Udp *)p; err_t e = UdpOpen(u);
    if(e) return e;
    pbuf_copy_partial(b, Big, b->tot_len, 0);
    return NetSendTo(u->s, Big, b->tot_len, ip4_addr_get_u32(ip_2_ip4(ip)), port) < 0 ? ERR_RTE : ERR_OK;
}
err_t udp_send(struct udp_pcb *p, struct pbuf *b) { return udp_sendto(p, b, &p->remote_ip, p->remote_port); }
void udp_remove(struct udp_pcb *p) { Udp *u = (Udp *)p; if(u->s != NET_NONE) NetClose(u->s, 0); memset(u, 0, sizeof(*u)); }
static void UdpRun(Udp *u) {
    uint32_t id = u->id, ip; int port, n;
    for(int i = 0; i < 64 && u->id == id && u->s != NET_NONE && (n = NetRecvFrom(u->s, Big, sizeof(Big), &ip, &port)) >= 0; i++) {
        struct pbuf *p = pbuf_alloc(PBUF_TRANSPORT, n, PBUF_RAM); ip_addr_t a;
        Moved = 1;
        if(!p) break;
        pbuf_take(p, Big, n);
        ip_addr_set_ip4_u32(&a, ip);
        if(u->pcb.recv) u->pcb.recv(u->pcb.recv_arg, &u->pcb, p, &a, port); else pbuf_free(p);
    }
}

/* ---- raw: WEB PING's echo requests, by Windows' own ping ---- */
static struct { struct raw_pcb pcb; int used; } R[4];
static struct { int used, raw; uint8_t head[8]; } P[NET_PINGS];
struct raw_pcb *raw_new(u8_t proto) {
    for(int i = 0; i < 4; i++) if(!R[i].used) { memset(&R[i], 0, sizeof(R[i])); R[i].used = 1; R[i].pcb.protocol = proto; return &R[i].pcb; }
    return NULL;
}
err_t raw_bind(struct raw_pcb *p, const ip_addr_t *ip) { (void)p; (void)ip; return ERR_OK; }
void raw_recv(struct raw_pcb *p, raw_recv_fn f, void *arg) { p->recv = f; p->recv_arg = arg; }
err_t raw_sendto(struct raw_pcb *p, struct pbuf *b, const ip_addr_t *ip) {
    uint8_t m[1508]; int n = b->tot_len, k;
    if(n < 8 || n > (int)sizeof(m)) return ERR_VAL;
    pbuf_copy_partial(b, m, n, 0);
    if(m[0] != ICMP_ECHO) return ERR_VAL;
    if((k = NetPing(ip4_addr_get_u32(ip_2_ip4(ip)), m + 8, n - 8, 10000)) < 0) return ERR_MEM;
    P[k].used = 1; P[k].raw = (int)((char *)p - (char *)R) / (int)sizeof(R[0]); memcpy(P[k].head, m, 8);
    return ERR_OK;
}
void raw_remove(struct raw_pcb *p) { int i = (int)((char *)p - (char *)R) / (int)sizeof(R[0]); R[i].used = 0; for(int k = 0; k < NET_PINGS; k++) if(P[k].raw == i) P[k].raw = -1; }
static void PingRun(int k) {
    uint8_t m[28 + 1500] = {0x45}; uint32_t ip; int n = NetPingDone(k, m + 28, 1500, &ip); ip_addr_t a;
    if(!n) return;
    P[k].used = 0; Moved = 1;
    if(n < 0 || P[k].raw < 0 || !R[P[k].raw].used || !R[P[k].raw].pcb.recv) return;
    memcpy(m + 20, P[k].head, 8); m[20] = ICMP_ER;
    struct pbuf *p = pbuf_alloc(PBUF_RAW, 28 + n, PBUF_RAM);
    if(!p) return;
    pbuf_take(p, m, 28 + n);
    ip_addr_set_ip4_u32(&a, ip);
    if(!R[P[k].raw].pcb.recv(R[P[k].raw].pcb.recv_arg, &R[P[k].raw].pcb, p, &a)) pbuf_free(p);
}

/* ---- names ---- */
static struct { dns_found_callback found; void *arg; char name[256]; } D[NET_NAMES];
static ip_addr_t DnsServer;
err_t dns_gethostbyname(const char *name, ip_addr_t *addr, dns_found_callback found, void *arg) {
    int k;
    if(ipaddr_aton(name, addr)) return ERR_OK;
    if(!*name || strlen(name) > 255) return ERR_ARG;
    if((k = NetName(name)) < 0) return ERR_MEM;
    D[k].found = found; D[k].arg = arg; strcpy(D[k].name, name);
    return ERR_INPROGRESS;
}
const ip_addr_t *dns_getserver(u8_t n) { (void)n; return &DnsServer; }
void dns_setserver(u8_t n, const ip_addr_t *a) { (void)n; (void)a; }        /* (Windows') */
static void NameRun(int k) {
    uint32_t ip; ip_addr_t a; int r = NetNameDone(k, &ip); dns_found_callback f = D[k].found;
    if(!r) return;
    D[k].found = NULL; Moved = 1;
    ip_addr_set_ip4_u32(&a, ip);
    f(D[k].name, r > 0 ? &a : NULL, D[k].arg);
}

/* ---- the interface: the PC's own, whichever way it is connected ---- */
void netif_set_addr(struct netif *n, const ip4_addr_t *ip, const ip4_addr_t *mask, const ip4_addr_t *gw) { (void)n; (void)ip; (void)mask; (void)gw; }
err_t dhcp_start(struct netif *n) { (void)n; return ERR_OK; }
void dhcp_stop(struct netif *n) { (void)n; }
static void Look(void) {
    struct netif *n = &cyw43_state.netif[CYW43_ITF_STA]; NetHere h;
    NetGetHere(&h);
    ip_addr_set_ip4_u32(&n->ip_addr, h.ip); ip_addr_set_ip4_u32(&n->netmask, h.mask); ip_addr_set_ip4_u32(&n->gw, h.gw);
    ip_addr_set_ip4_u32(&DnsServer, h.dns);
    memcpy(n->hwaddr, h.mac, 6); n->hwaddr_len = 6; n->mtu = 1500;
    n->flags = NETIF_FLAG_UP | NETIF_FLAG_BROADCAST | (h.up ? NETIF_FLAG_LINK_UP : 0);
    netif_list = netif_default = n;
}

/* ---- the chip ---- */
static int (*ScanCb)(void *, const cyw43_ev_scan_result_t *); static void *ScanEnv;
static void ScanRun(void) {
    NetWifi w; int r;
    while((r = NetScanGet(&w)) > 0) {
        cyw43_ev_scan_result_t e = {0};
        memcpy(e.bssid, w.bssid, 6); strcpy((char *)e.ssid, w.ssid); e.ssid_len = strlen(w.ssid);
        e.channel = w.channel; e.rssi = w.rssi; e.auth_mode = w.sec;
        ScanCb(ScanEnv, &e);
    }
    if(r < 0) cyw43_state.wifi_scan_state = 2;
    if(r == -2) { extern void web_async_set_error(const char *); web_async_set_error("Windows does not allow it: Settings, Privacy, Location"); }
    if(r == -3) { extern void web_async_set_error(const char *); web_async_set_error("The PC's Wi-Fi is switched off"); }
}
void cyw43_arch_poll(void) {
    static uint32_t last; uint32_t now = sys_now(); int was = WebInCallback;
    WebInCallback = 1; Moved = 0;
    if(now - last >= 250 || !netif_list) { last = now; Look(); }
    for(int i = 0; i < TCPS; i++) if(T[i].id) TcpRun(&T[i], now);
    for(int i = 0; i < UDPS; i++) if(U[i].id) UdpRun(&U[i]);
    for(int i = 0; i < NET_NAMES; i++) if(D[i].found) NameRun(i);
    for(int i = 0; i < NET_PINGS; i++) if(P[i].used) PingRun(i);
    if(cyw43_state.wifi_scan_state == 1) ScanRun();
    sys_check_timeouts();
    WebInCallback = was;
}
void WinNetRest(void) { if(!Moved) WinRelax(); }        /* a command's wait (NetYield): not a busy loop while nothing comes */
static uint8_t Block[NET_BLOCK_SIZE] __attribute__((aligned(16)));
int cyw43_arch_init(void) {
    if(!NetBlock) { NetBlock = Block; mem_init(); memp_init(); }
    Look();
    return 0;
}
int cyw43_arch_init_with_country(uint32_t c) { (void)c; return cyw43_arch_init(); }
void cyw43_arch_deinit(void) {}
void cyw43_arch_enable_sta_mode(void) { cyw43_state.itf_state |= 1 << CYW43_ITF_STA; }
void cyw43_arch_disable_sta_mode(void) {}
int cyw43_arch_wifi_connect_timeout_ms(const char *ssid, const char *pw, uint32_t auth, uint32_t ms) { (void)ssid; (void)pw; (void)auth; (void)ms; return PICO_OK; }
void cyw43_arch_gpio_put(uint g, bool v) { (void)g; (void)v; }
bool cyw43_arch_gpio_get(uint g) { (void)g; return false; }
int cyw43_wifi_pm(cyw43_t *c, uint32_t pm) { (void)c; (void)pm; return 0; }
int cyw43_wifi_link_status(cyw43_t *c, int itf) { return itf == CYW43_ITF_STA && c->netif[itf].flags & NETIF_FLAG_LINK_UP ? CYW43_LINK_JOIN : CYW43_LINK_DOWN; }
int cyw43_tcpip_link_status(cyw43_t *c, int itf) { return cyw43_wifi_link_status(c, itf) == CYW43_LINK_JOIN ? CYW43_LINK_UP : CYW43_LINK_DOWN; }
int cyw43_wifi_leave(cyw43_t *c, int itf) { (void)c; (void)itf; return 0; }
int cyw43_wifi_get_rssi(cyw43_t *c, int32_t *rssi) { (void)c; *rssi = 0; return -1; }
int cyw43_ioctl(cyw43_t *c, uint32_t cmd, size_t len, uint8_t *buf, uint32_t itf) { (void)c; (void)cmd; (void)len; (void)buf; (void)itf; return -1; }
int cyw43_wifi_scan(cyw43_t *c, cyw43_wifi_scan_options_t *o, void *env, int (*cb)(void *, const cyw43_ev_scan_result_t *)) {
    (void)o;
    if(NetScan()) return -1;
    ScanCb = cb; ScanEnv = env; c->wifi_scan_state = 1;
    return 0;
}
/* what else WebMite_cmm2.c and WiFi.c ask for */
uint32_t cyw43_cmm2_bus_errors(void) { return 0; }
void cyw43_fw_release(void) {}
int cyw43_bluetooth_hci_init(void) { return -1; }
bool usbwifi_tls_config_lost(struct altcp_tls_config *c) { (void)c; return false; }
void bt_audio_stream_stop(void) {}
int WifiOnAdapter;
bool usbwifi_here(void) { return false; }
void *SecureZeroMemory(void *p, size_t n) { volatile char *q = p; while(n--) *q++ = 0; return p; }
/* the "board's" number: Windows' own for this PC, mixed so that it cannot be read back */
uint32_t HAL_GetUIDw0(void) { return OsMachine(0); }
uint32_t HAL_GetUIDw1(void) { return OsMachine(1); }
uint32_t HAL_GetUIDw2(void) { return OsMachine(2); }

void WinResetNet(void) {                        /* before the firmware's variables are put back: every connection ended */
    for(int i = 0; i < TCPS; i++) if(T[i].id && T[i].s != NET_NONE) NetClose(T[i].s, 0);
    for(int i = 0; i < UDPS; i++) if(U[i].id && U[i].s != NET_NONE) NetClose(U[i].s, 0);
    memset(T, 0, sizeof(T)); memset(U, 0, sizeof(U)); memset(R, 0, sizeof(R)); memset(P, 0, sizeof(P)); memset(D, 0, sizeof(D));
    memset(&cyw43_state, 0, sizeof(cyw43_state));
    netif_list = netif_default = NULL; NetBlock = NULL;
    NetReset();
}
uint32_t cyw43_cmm2_last_call_ms(void) { return cyw43_hal_ticks_ms(); }      /* (LoaderNet.c: when the radio was last seen to: always just now) */
