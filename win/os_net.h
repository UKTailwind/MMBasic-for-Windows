/* The network from Windows: sockets that never wait, and what may take time (names, ping, the PC's addresses, the list
   of Wi-Fi networks) on threads of its own. Addresses are IPv4 in network order, as lwIP's are; ports are plain numbers. */
#ifndef OS_NET_H
#define OS_NET_H
#include <stdint.h>
typedef uintptr_t NetS;
#define NET_NONE (~(NetS)0)
enum { NET_WAIT = -1, NET_LOST = -2, NET_INUSE = -3, NET_FAIL = -4, NET_TIMEOUT = -5, NET_DENIED = -6 };
void NetInit(void);
void NetReset(void);                                            /* what is under way is forgotten */
NetS NetTcpConnect(uint32_t ip, int port, int *err);
int NetTcpState(NetS s);                                        /* 1 connected, 0 not yet, NET_LOST refused, NET_TIMEOUT */
NetS NetTcpListen(int port, int backlog, int *err);
NetS NetTcpAccept(NetS l, uint32_t *ip, int *port);             /* NET_NONE: nobody */
int NetSend(NetS s, const void *p, int n);                      /* bytes taken, or NET_LOST */
int NetRecv(NetS s, void *p, int n);                            /* bytes, 0 the other end has closed, NET_WAIT, NET_LOST */
void NetEnd(NetS s);                                            /* nothing more to send */
void NetClose(NetS s, int reset);
NetS NetUdp(int port, int *err);
int NetPort(NetS s);
int NetSendTo(NetS s, const void *p, int n, uint32_t ip, int port);
int NetRecvFrom(NetS s, void *p, int n, uint32_t *ip, int *port);
#define NET_NAMES 8
int NetName(const char *name);                                  /* a number, or -1 */
int NetNameDone(int k, uint32_t *ip);                           /* 0 not yet, 1 found, -1 not found; then free again */
#define NET_PINGS 8
int NetPing(uint32_t ip, const void *data, int n, int ms);      /* a number, or -1 */
int NetPingDone(int k, void *data, int max, uint32_t *ip);      /* 0 not yet, bytes, -1 no answer; then free again */
typedef struct { int up; uint32_t ip, mask, gw, dns; uint8_t mac[6]; } NetHere;
void NetGetHere(NetHere *h);
typedef struct { uint8_t bssid[6]; char ssid[33]; int channel, rssi, sec; } NetWifi;
int NetScan(void);                                              /* 0 started, -1 no Wi-Fi here */
int NetScanGet(NetWifi *w);                                     /* 1 one, 0 none yet, -1 no more, -2 Windows refused, -3 the Wi-Fi is off */
uint32_t NetRandom(void);
#endif
