/* Linux: a Raspberry Pi's 40-pin connector, for win/pins.c, by what Linux itself keeps for programs: /dev/gpiochip* for the lines and their
   changes, /dev/i2c-* and /dev/spidev* where they are switched on. No chip's address is known here, and no library is needed.
   PWM and WS2812 lamps: on a Pi 5 its pulse machines (/dev/pio0) do them exactly, four at a time; else a thread here changes the pin in time.
   The lines are asked for one by one, as a program sets them up, and given back as inputs. What Linux has a pin for itself is left to it. */
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <linux/gpio.h>
#include <linux/i2c.h>
#include <linux/i2c-dev.h>
#include <linux/spi/spidev.h>
#include <sys/epoll.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include "os.h"
#include "lin.h"
#if __has_include(<misc/rp1_pio_if.h>)
#include <misc/rp1_pio_if.h>
#define PIO 1
#elif defined(__aarch64__)
#warning "misc/rp1_pio_if.h is not here (Raspberry Pi's kernel headers): no exact pulses on a Pi 5"
#endif
void WinTickNow(void);
uint64_t OsMicrosOf(uint64_t ns);
#define N 28
static int Pi = -1, Chip = -1, Denied, Fd[N], Ep = -1;
static uint8_t On[N];                           /* the edges asked for */
static volatile uint8_t Lvl[N]; static volatile uint32_t Count[N]; static uint32_t Seq[N]; static int Over[N];
static pthread_mutex_t Lock = PTHREAD_MUTEX_INITIALIZER; static volatile int Ending;
volatile int OsPinNews;
#define RING 1024
static OsEdge Ring[RING]; static volatile uint32_t Rh, Rt;

static int Text(const char *path, char *b, int n) { int f = open(path, O_RDONLY | O_CLOEXEC), k = f < 0 ? -1 : read(f, b, n - 1); if(f >= 0) close(f); b[k < 0 ? 0 : k] = 0; return k > 0; }
int OsPins(void) {                              /* 0, or which Raspberry Pi */
    char m[128], d[32];
    if(Pi >= 0) return Pi;
    Pi = 0;
    memset(Fd, -1, sizeof(Fd));
    if(OsOptionText("nopins") || getenv("MMBASIC_NOPINS") || !Text("/proc/device-tree/model", m, sizeof(m)) || !strstr(m, "Raspberry Pi")) return 0;
    for(int i = 0; i < 32 && Chip < 0; i++) {
        struct gpiochip_info c; int f;
        sprintf(d, "/dev/gpiochip%d", i); f = open(d, O_RDWR | O_CLOEXEC);
        if(f < 0) { if(errno == EACCES) Denied = 1; continue; }
        memset(&c, 0, sizeof(c));
        if(ioctl(f, GPIO_GET_CHIPINFO_IOCTL, &c) || strncmp(c.label, "pinctrl-", 8) || c.lines < N) { close(f); continue; }
        Chip = f; Pi = !strcmp(c.label, "pinctrl-rp1") ? 5 : !strcmp(c.label, "pinctrl-bcm2711") ? 4 : 3;
    }
    if(Chip < 0 && Denied) Pi = strstr(m, "Pi 5") || strstr(m, "Pi 500") || strstr(m, "Module 5") ? 5 : 4;
    OsLog("%s: its connector %s", m, Chip >= 0 ? "is there" : Denied ? "is not for this user" : "is not found");
    return Pi;
}
const char *OsPinSerial(void) {                 /* the serial port on pins 8 and 10, its name in /dev, if it is switched on */
    static char l[64]; int n; char *q;
    if(OsPins() == 5) return access("/dev/ttyAMA0", F_OK) ? NULL : "ttyAMA0";
    if(!Pi || (n = readlink("/dev/serial0", l, sizeof(l) - 1)) <= 0) return NULL;
    l[n] = 0; q = strrchr(l, '/');
    return q ? q + 1 : l;
}
static const char *Others(int g) {              /* what Linux has the line for */
    if(g == 2 || g == 3) return access("/dev/i2c-1", F_OK) ? NULL : "Linux has it for I2C";
    if(g < 2) return access("/dev/i2c-0", F_OK) ? NULL : "Linux has it for I2C";
    if(g >= 9 && g <= 11) return access("/dev/spidev0.0", F_OK) ? NULL : "Linux has it for SPI";
    if(g >= 19 && g <= 21) return access("/dev/spidev1.0", F_OK) ? NULL : "Linux has it for SPI";
    if(g == 14 || g == 15) return OsPinSerial() ? "Linux has it for its serial port" : NULL;
    return NULL;
}

/* ---- the lines ---- */
#define RESTS(g) ((g) <= 8 ? OSPIN_UP : OSPIN_DOWN)             /* the pull a line has when the Pi starts */
static void Config(struct gpio_v2_line_config *c, int mode, int pull, int level, int edges) {
    memset(c, 0, sizeof(*c));
    c->flags = mode == OSPIN_IN ? GPIO_V2_LINE_FLAG_INPUT : mode == OSPIN_OUT ? GPIO_V2_LINE_FLAG_OUTPUT : GPIO_V2_LINE_FLAG_OUTPUT | GPIO_V2_LINE_FLAG_OPEN_DRAIN;
    if(mode != OSPIN_OUT) c->flags |= pull == OSPIN_UP ? GPIO_V2_LINE_FLAG_BIAS_PULL_UP : pull == OSPIN_DOWN ? GPIO_V2_LINE_FLAG_BIAS_PULL_DOWN : GPIO_V2_LINE_FLAG_BIAS_DISABLED;
    if(edges & OSPIN_RISE) c->flags |= GPIO_V2_LINE_FLAG_EDGE_RISING;
    if(edges & OSPIN_FALL) c->flags |= GPIO_V2_LINE_FLAG_EDGE_FALLING;
    if(mode != OSPIN_IN) { c->num_attrs = 1; c->attrs[0].mask = 1; c->attrs[0].attr.id = GPIO_V2_LINE_ATTR_ID_OUTPUT_VALUES; c->attrs[0].attr.values = level; }
}
/* pins 24 and 26 (GPIO 8 and 7) are select lines of Linux's SPI when that is switched on, and no one else can have them: as outputs they are
   worked through it. An empty message that keeps its select line makes it low, one that does not makes it high again. */
static int CsFd[2] = {-1, -1}, CsLow[2];
#define CS(g) (((g) == 8 || (g) == 7) && CsFd[8 - (g)] >= 0)
static int SpiSend(int fd, const void *t, void *r, int n, uint32_t hz, int keep) {
    struct spi_ioc_transfer x; memset(&x, 0, sizeof(x));
    x.tx_buf = (uintptr_t)t; x.rx_buf = (uintptr_t)r; x.len = n; x.speed_hz = hz; x.bits_per_word = 8; x.cs_change = keep;
    return ioctl(fd, SPI_IOC_MESSAGE(1), &x) >= 0;
}
static void Select(int k, int level) { if(CsLow[k] == !level) return; CsLow[k] = !level; SpiSend(CsFd[k], NULL, NULL, 0, 1000000, !level); }
static void *Changes(void *p);
static const char *SetLine(int g, int mode, int pull, int level, int edges) {           /* with the lock */
    static char m[100]; struct gpio_v2_line_config c; const char *only = "it is Linux's SPI's select line: only DOUT is possible";
    if(CS(g)) {
        if(mode == OSPIN_OUT) { Select(8 - g, level); return NULL; }
        Select(8 - g, 1); close(CsFd[8 - g]); CsFd[8 - g] = -1;
        return mode == OSPIN_FREE ? NULL : only;
    }
    if(mode == OSPIN_FREE) {
        if(Fd[g] < 0) return NULL;
        Config(&c, OSPIN_IN, RESTS(g), 0, 0); ioctl(Fd[g], GPIO_V2_LINE_SET_CONFIG_IOCTL, &c);
        On[g] = 0; close(Fd[g]); Fd[g] = -1;
        return NULL;
    }
    if(edges && Ep < 0) { Ep = epoll_create1(EPOLL_CLOEXEC); OsThread(Changes, NULL); }
    Config(&c, mode, pull, level, edges);
    if(Fd[g] >= 0) { if(ioctl(Fd[g], GPIO_V2_LINE_SET_CONFIG_IOCTL, &c)) return strerror(errno); }
    else {
        struct gpio_v2_line_request r; const char *o = Others(g);
        if(o) return o;
        if(Chip < 0) return "this user may not use the pins: see the group gpio in the guide";
        memset(&r, 0, sizeof(r));
        r.offsets[0] = g; r.num_lines = 1; r.config = c; r.event_buffer_size = 1024; strcpy(r.consumer, "MMBasic");
        if(ioctl(Chip, GPIO_V2_GET_LINE_IOCTL, &r) || r.fd < 0) {
            struct gpio_v2_line_info i; int e = errno;
            memset(&i, 0, sizeof(i)); i.offset = g;
            if((e != EBUSY && e != EINVAL) || ioctl(Chip, GPIO_V2_GET_LINEINFO_IOCTL, &i) || !(i.flags & GPIO_V2_LINE_FLAG_USED)) return strerror(e);       /* (EINVAL: a driver has the pin) */
            if((g == 8 || g == 7) && !strncmp(i.consumer, "spi0 CS", 7)) {
                if(mode != OSPIN_OUT) return only;
                if((CsFd[8 - g] = open(g == 8 ? "/dev/spidev0.0" : "/dev/spidev0.1", O_RDWR | O_CLOEXEC)) >= 0) { CsLow[8 - g] = 0; Select(8 - g, level); return NULL; }
            }
            snprintf(m, sizeof(m), "Linux has it in use (%.31s)", *i.consumer ? i.consumer : "by another program");
            return m;
        }
        Fd[g] = r.fd; fcntl(Fd[g], F_SETFL, O_NONBLOCK); fcntl(Fd[g], F_SETFD, FD_CLOEXEC);
        On[g] = 0;
    }
    Seq[g] = 0; Over[g] = 0;
    if(edges != On[g]) {
        struct epoll_event e = {EPOLLIN, {.u32 = g}};
        if(edges && !On[g]) epoll_ctl(Ep, EPOLL_CTL_ADD, Fd[g], &e); else if(!edges) epoll_ctl(Ep, EPOLL_CTL_DEL, Fd[g], &e);
        On[g] = edges;
    }
    if(edges) Lvl[g] = OsPinGet(g);
    return NULL;
}
const char *OsPinSet(int g, int mode, int pull, int level, int edges) {
    const char *r;
    pthread_mutex_lock(&Lock); r = Ending && mode > OSPIN_IN ? "MMBasic is ending" : SetLine(g, mode, pull, level, edges); pthread_mutex_unlock(&Lock);
    return r;
}
void OsPinPut(int g, int level) { if(CS(g)) { Select(8 - g, level); return; } struct gpio_v2_line_values v = {level != 0, 1}; ioctl(Fd[g], GPIO_V2_LINE_SET_VALUES_IOCTL, &v); }
int OsPinGet(int g) { if(CS(g)) return !CsLow[8 - g]; struct gpio_v2_line_values v = {0, 1}; ioctl(Fd[g], GPIO_V2_LINE_GET_VALUES_IOCTL, &v); return v.bits & 1; }
/* how long a turn this thread asks of Linux (6.12 and later), in ns: a long one is not cut short, and who asks for a short one gets it sooner. 0: the usual 3 ms */
static void Turn(uint64_t ns) {
    struct { uint32_t size, policy; uint64_t flags; int32_t nice; uint32_t prio; uint64_t runtime, deadline, period; } a = {sizeof(a), 0, 0, getpriority(PRIO_PROCESS, syscall(SYS_gettid)), 0, ns, 0, 0};
    syscall(SYS_sched_setattr, 0, &a, 0);
}
/* real-time for this thread: nothing but Linux itself stops it then. Only where the user may: a line in /etc/security/limits.d (the guide) */
static int Real(int prio) {
    struct sched_param a = {prio};
    return syscall(SYS_sched_setscheduler, 0, prio ? SCHED_FIFO : SCHED_OTHER, &a) == 0;
}
/* A part whose times are in microseconds (a DHT, one-wire): 1 it comes, 2 it begins now, 0 it is over, -1 it is over whatever began (an error);
   3 it is now (nothing waits first: a PULSE), 4 it is now and may last (PULSIN): MMBasic's tick goes on. Real-time, if this user may; if
   not, as with most: no tick's signal, a processor that has none of the Pi's interrupts (the first has them all), and a turn of 20 ms
   that is a new one at 2, as the last was given back. The clock first goes to its highest (100 ms, and it stays for 5 s): each change of it
   stops the processor for up to 0.1 ms. */
void OsExact(int on) {
    static cpu_set_t was; static sigset_t sig; static int depth, cur = -1, top, real; static uint64_t seen;
    char b[16]; cpu_set_t c; sigset_t m; int n;
    if(on == 2) { if(depth == 1 && !real) sched_yield(); return; }
    if(on < 0) { if(!depth) return; depth = 1; on = 0; }
    if(on ? depth++ : --depth) return;
    if(!on) { if(real) Real(0); real = 0; Turn(0); sched_setaffinity(0, sizeof(was), &was); pthread_sigmask(SIG_SETMASK, &sig, NULL); return; }
    if(on == 1) {
        if(cur < 0 && Text("/sys/devices/system/cpu/cpu0/cpufreq/scaling_max_freq", b, sizeof(b))) { top = atoi(b); cur = open("/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq", O_RDONLY | O_CLOEXEC); }
        if(cur >= 0 && OsMicros() - seen > 1000000) for(uint64_t end = OsMicros() + 250000; (n = pread(cur, b, sizeof(b) - 1, 0)) > 0 && (b[n] = 0, atoi(b) < top) && OsMicros() < end; ) for(uint64_t t = OsMicros() + 500; OsMicros() < t; ) {}
        seen = OsMicros();
    }
    sigemptyset(&m); if(on != 4) sigaddset(&m, SIGUSR1); pthread_sigmask(SIG_BLOCK, &m, &sig);
    sched_getaffinity(0, sizeof(was), &was); c = was; CPU_CLR(0, &c); if(CPU_COUNT(&c)) sched_setaffinity(0, sizeof(c), &c);
    if(!(real = CPU_COUNT(&was) > 1 && Real(10))) Turn(20000000);
}
int OsPinLevel(int g, uint32_t *n) { *n = Count[g]; ORDER(); return Lvl[g]; }

/* what Linux has seen change, taken by a thread and given to the interpreter's, as an interrupt */
static void Took(int g, const struct gpio_v2_line_event *e) {
    uint32_t s = e->line_seqno; int n = 1, rise = e->id == GPIO_V2_LINE_EVENT_RISING_EDGE;
    if(Seq[g] && s > Seq[g]) n = s - Seq[g];    /* (some were lost when there were too many: Linux numbers them) */
    Seq[g] = s;
    Lvl[g] = rise; ORDER(); Count[g] += n;
    if(On[g] & OSPIN_QUIET) return;
    n += Over[g]; Over[g] = 0;
    if(Rh - Rt >= RING) { Over[g] = n; return; }
    Ring[Rh % RING] = (OsEdge){(uint8_t)g, (uint8_t)rise, n, OsMicrosOf(e->timestamp_ns)}; ORDER();
    Rh++;
}
static void *Changes(void *p) {
    struct epoll_event w[N]; struct gpio_v2_line_event e[64]; int k, n, tell;
    (void)p; setpriority_self(-10);
    for(;;) {
        if((k = epoll_wait(Ep, w, N, -1)) < 0) continue;
        pthread_mutex_lock(&Lock);
        tell = 0;
        for(int i = 0; i < k; i++) {
            int g = w[i].data.u32;
            if(Fd[g] < 0 || !On[g]) continue;
            while((n = read(Fd[g], e, sizeof(e))) > 0) { for(int j = 0; j < n / (int)sizeof(e[0]); j++) Took(g, &e[j]); if(n < (int)sizeof(e)) break; }
            if(!(On[g] & OSPIN_QUIET)) tell = 1;
        }
        pthread_mutex_unlock(&Lock);
        ORDER();
        if(tell && !OsPinNews) { OsPinNews = 1; WinTickNow(); }
        OsTickWake();                           /* (a PAUSE looks for its interrupts) */
    }
    return NULL;
}
int OsPinEdge(OsEdge *e) {
    if(Rt == Rh) return 0;
    ORDER(); *e = Ring[Rt % RING]; ORDER(); Rt++;
    return 1;
}

/* ---- PWM ---- */
static struct { volatile uint64_t per, high; uint64_t isper, ishigh, next, rise; int8_t sm; uint8_t soft, level; } P[N];         /* what is wanted of a line, in ns, and what it does */
static volatile uint32_t Wanted, Done; static int PwmThread;
static uint64_t Now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000000ull + t.tv_nsec; }
#ifdef PIO
/* the Pi 5's pulse machines: four, that do one instruction of theirs each 5 ns. Two small programs, from Raspberry Pi's own examples */
static int PioFd = -1, PioTried, PwmAt = -1, LampAt = -1, SmUsed; static pthread_mutex_t PioLock = PTHREAD_MUTEX_INITIALIZER;
static const uint16_t PwmCode[7] = {0x9080, 0xA027, 0xA046, 0x00A5, 0x1806, 0xA042, 0x0083};
        /* pull noblock side 0 | mov x, osr | mov y, isr | next: jmp x!=y, low | jmp on side 1 | low: nop | on: jmp y--, next */
static int Pio(void) { if(PioFd < 0 && !PioTried) { PioTried = 1; if(OsPins() == 5) PioFd = open("/dev/pio0", O_RDWR | O_CLOEXEC); } return PioFd >= 0; }
static int Program(const uint16_t *code, int n) {
    struct rp1_pio_add_program_args a = {n, RP1_PIO_ORIGIN_ANY, {0}};
    memcpy(a.instrs, code, n * 2);
    return ioctl(PioFd, PIO_IOC_ADD_PROGRAM, &a);
}
static void Unprogram(int at, int n) { struct rp1_pio_remove_program_args a = {n, at}; ioctl(PioFd, PIO_IOC_REMOVE_PROGRAM, &a); }
static int Claim(void) {
    for(int i = 0; i < 4; i++) if(!(SmUsed & 1 << i)) { struct rp1_pio_sm_claim_args a = {1 << i}; if(ioctl(PioFd, PIO_IOC_SM_CLAIM, &a) >= 0) { SmUsed |= 1 << i; return i; } }
    return -1;
}
static void Unclaim(int i) { struct rp1_pio_sm_claim_args a = {1 << i}; ioctl(PioFd, PIO_IOC_SM_UNCLAIM, &a); SmUsed &= ~(1 << i); }
static void Run(int i, int on) { struct rp1_pio_sm_set_enabled_args a = {1 << i, on, 0}; ioctl(PioFd, PIO_IOC_SM_SET_ENABLED, &a); }
static void Exec(int i, uint16_t instr) { struct rp1_pio_sm_exec_args a = {i, instr, 0, 0}; ioctl(PioFd, PIO_IOC_SM_EXEC, &a); }
static void Put(int i, uint32_t v) { struct rp1_pio_sm_put_args a = {i, 1, 0, v}; ioctl(PioFd, PIO_IOC_SM_PUT, &a); }
static void Empty(int i) { struct rp1_pio_sm_clear_fifos_args a = {i}; ioctl(PioFd, PIO_IOC_SM_CLEAR_FIFOS, &a); }
static int Machine(int i, int g, int at, int n, uint32_t div, uint32_t exec, uint32_t shift, int sidebits) {     /* set up for the line, not yet running */
    struct rp1_gpio_init_args gi = {g}; struct rp1_gpio_set_function_args fn = {g, RP1_GPIO_FUNC_PIO}; struct rp1_pio_sm_set_pindirs_args d = {i, 0, 1u << g, 1u << g}; struct rp1_pio_sm_set_pins_args v = {i, 0, 0, 1u << g};
    struct rp1_pio_sm_init_args s = {i, at, {div, exec | (uint32_t)(at + n - 1) << 12 | (uint32_t)at << 7, shift | 1u << 18 | 1u << 19, (uint32_t)g << 10 | (uint32_t)sidebits << 29}};
    ioctl(PioFd, PIO_IOC_SM_SET_PINS, &v); ioctl(PioFd, PIO_IOC_SM_SET_PINDIRS, &d);
    if(ioctl(PioFd, PIO_IOC_SM_INIT, &s) < 0) return 0;
    return ioctl(PioFd, PIO_IOC_GPIO_INIT, &gi) >= 0 && ioctl(PioFd, PIO_IOC_GPIO_SET_FUNCTION, &fn) >= 0;           /* (the first makes the pin an input, the second gives it to the machine) */
}
static void Force(int g, int over) { struct rp1_gpio_set_args a = {g, over}; ioctl(PioFd, PIO_IOC_GPIO_SET_OUTOVER, &a); }        /* 0 the machine's, 2 low, 3 high */
static void Level(int g) {
    uint64_t c = P[g].high / 5;
    Empty(P[g].sm); Put(P[g].sm, c > 2 ? (c - 1) / 3 : 0);
    Force(g, P[g].high == 0 ? 2 : P[g].high >= P[g].per ? 3 : 0);
}
static int Exact(int g) {                       /* the line by a machine: 0, there is none */
    if(!Pio() || (PwmAt < 0 && (PwmAt = Program(PwmCode, 7)) < 0) || (P[g].sm = Claim()) < 0) return 0;
    if(!Machine(P[g].sm, g, PwmAt, 7, 1 << 16, 1u << 30, 0, 2)) { Unclaim(P[g].sm); P[g].sm = -1; return 0; }
    return 1;
}
static void Cycle(int g) {
    Run(P[g].sm, 0); Empty(P[g].sm);
    Put(P[g].sm, (uint32_t)((P[g].per + 7) / 15 > 2 ? (P[g].per + 7) / 15 - 2 : 1)); Exec(P[g].sm, 0x8080); Exec(P[g].sm, 0x60C0); Exec(P[g].sm, PwmAt);      /* pull; out isr, 32; jmp to the start */
    Level(g); Run(P[g].sm, 1);
}
static void Finish(int g) { Force(g, 2); Run(P[g].sm, 0); Empty(P[g].sm); OsPinSet(g, OSPIN_IN, RESTS(g), 0, 0); Force(g, 0); OsPinSet(g, OSPIN_FREE, 0, 0, 0); Unclaim(P[g].sm); P[g].sm = -1; }
#endif
/* Linux's own pulses, in two ways, for a line that it was given in config.txt:
   dtoverlay=pwm: the Pi's PWM hardware, GPIO18 only of ours: exact, whatever the computer does. Its clock is the headphone socket's too, which changes
   it without Linux knowing (a servo would go against its stop): so never with that socket on, and the clock is measured at the first start.
   dtoverlay=pwm-gpio,gpio=N: the kernel's timer, any line: within 5 us at rest, 35 us with MMBasic drawing, and seldom 1 ms late with a busy disk. */
static struct { int8_t chip, looked, hard; uint64_t per; double clock; } K[N];     /* the line's chip + 1; clock: how much slower it runs than Linux thinks */
static int KPut(int g, const char *what, uint64_t v) {
    char p[80], b[24]; int f, n = snprintf(b, sizeof(b), "%llu", (unsigned long long)v), r;
    snprintf(p, sizeof(p), "/sys/class/pwm/pwmchip%d/%s", K[g].chip - 1, what);
    if((f = open(p, O_WRONLY | O_CLOEXEC)) < 0) return 0;
    r = write(f, b, n) == n; close(f);
    return r;
}
static volatile uint32_t *Regs(void) {          /* the lines' registers, to read */
    static volatile uint32_t *m; static int looked; int f;
    if(!looked) { looked = 1; if((f = open("/dev/gpiomem", O_RDONLY | O_SYNC | O_CLOEXEC)) >= 0) { void *a = mmap(NULL, 4096, PROT_READ, MAP_SHARED, f, 0); if(a != MAP_FAILED) m = a; close(f); } }
    return m;
}
static int Clock(int g) {                       /* the hardware's true speed, by a hundred pulses of 10 us, which no servo follows; 0: there are none */
    volatile uint32_t *m = Regs(); double s[9], x; uint64_t t, from = 0, end = Now() + 60000000; int n = 0, k = 0, was = 1, l;
    while(k < 9 && (t = Now()) < end) {
        l = m[13] >> g & 1;
        if(l && !was) { if(!from) from = t; else if(++n == 10) { s[k++] = (double)(t - from) / 1e6; from = t; n = 0; } }     /* ten of 100 us */
        was = l;
    }
    if(k < 9) return 0;
    for(int i = 0; i < 9; i++) for(int j = i + 1; j < 9; j++) if(s[j] < s[i]) { x = s[i]; s[i] = s[j]; s[j] = x; }
    K[g].clock = s[4] > .99 && s[4] < 1.01 ? 1 : s[4];          /* (the middle one: this thread may have been held up in some) */
    return 1;
}
static int Kernel(int g) {                      /* has it one? */
    char p[80]; unsigned char b[16]; int f, n;
    if(K[g].looked) return K[g].chip;
    K[g].looked = 1;
    for(int c = 0; c < 32 && !K[g].chip; c++) {
        snprintf(p, sizeof(p), "/sys/class/pwm/pwmchip%d/device/of_node/compatible", c);
        if((f = open(p, O_RDONLY | O_CLOEXEC)) < 0) continue;
        n = read(f, b, 8); close(f);
        if(g == 18 && n == 8 && !memcmp(b, "brcm,bcm", 8)) {     /* (the first of a Pi 4's two, and the line must be switched to it: alternative 5) */
            char l[200]; volatile uint32_t *m = Regs();
            snprintf(p, sizeof(p), "/sys/class/pwm/pwmchip%d", c);
            if((n = readlink(p, l, sizeof(l) - 1)) > 0 && (l[n] = 0, strstr(l, "20c000.pwm")) && m && (m[1] >> 24 & 7) == 2) { K[g].chip = c + 1; K[g].hard = 1; }
            continue;
        }
        if(n != 8 || memcmp(b, "pwm-gpio", 8)) continue;
        snprintf(p, sizeof(p), "/sys/class/pwm/pwmchip%d/device/of_node/gpios", c);
        if((f = open(p, O_RDONLY | O_CLOEXEC)) < 0) continue;
        n = read(f, b, 12); close(f);
        if(n == 12 && b[7] == g) K[g].chip = c + 1;     /* (the controller, the line, its flags: four bytes each) */
    }
    return K[g].chip;
}
static int KRun1(int g, uint64_t per, uint64_t high) {
    if(!per) { KPut(g, "pwm0/enable", 0); KPut(g, "unexport", 0); K[g].per = 0; return 1; }
    if(!K[g].per) {
        KPut(g, "export", 0);
        for(int i = 0; i < 200 && !KPut(g, "pwm0/duty_cycle", 0); i++) OsSleepMs(10);       /* (Linux gives us the files a moment later) */
        if(K[g].hard && !K[g].clock) {           /* (once: nothing else changes it while the headphone socket is off) */
            KPut(g, "pwm0/period", 100000); KPut(g, "pwm0/duty_cycle", 10000); KPut(g, "pwm0/enable", 1);
            int ok = Clock(g);
            KPut(g, "pwm0/enable", 0); KPut(g, "pwm0/duty_cycle", 0);
            if(!ok) { KPut(g, "unexport", 0); return 0; }
        }
    }
    if(K[g].hard) { per = per / K[g].clock + .5; high = high / K[g].clock + .5; }
    if(!K[g].per && !KPut(g, "pwm0/period", per)) { KPut(g, "unexport", 0); return 0; }
    if(per < K[g].per) { KPut(g, "pwm0/duty_cycle", high); KPut(g, "pwm0/period", per); } else { if(per != K[g].per) KPut(g, "pwm0/period", per); KPut(g, "pwm0/duty_cycle", high); }
    if(!K[g].per && !KPut(g, "pwm0/enable", 1)) return 0;
    K[g].per = per;
    return 1;
}
static int KRun(int g, uint64_t per, uint64_t high) {           /* per 0: off. Linux times the pulses on the processor that starts them: the last one, as the first has all the other devices' interrupts */
    cpu_set_t was, one; int n = sysconf(_SC_NPROCESSORS_ONLN), set = n > 1 && !sched_getaffinity(0, sizeof(was), &was), r;
    if(set) { CPU_ZERO(&one); CPU_SET(n - 1, &one); set = !sched_setaffinity(0, sizeof(one), &one); }
    r = KRun1(g, per, high);
    if(set) sched_setaffinity(0, sizeof(was), &was);
    return r;
}
static void Apply(int g) {
    uint64_t per = P[g].per, high = P[g].high;
    if(per == P[g].isper && high == P[g].ishigh) return;
    if(K[g].per || (per && Pi != 5 && !P[g].soft && Kernel(g))) { if(KRun(g, per, high)) { P[g].isper = per; P[g].ishigh = high; return; } K[g].chip = 0; }
#ifdef PIO
    pthread_mutex_lock(&PioLock);
    if(!per && P[g].sm >= 0 && !P[g].soft) Finish(g);
    else if(per && !P[g].soft) {
        if(P[g].sm < 0 && !Exact(g)) P[g].soft = 1;
        else if(per != P[g].isper) Cycle(g);
        else Level(g);
    }
    pthread_mutex_unlock(&PioLock);
#else
    if(per) P[g].soft = 1;
#endif
    if(P[g].soft) {
        if(!per) { OsPinSet(g, OSPIN_FREE, 0, 0, 0); P[g].soft = 0; }
        else if(!P[g].isper || Fd[g] < 0) { OsPinSet(g, OSPIN_OUT, 0, 0, 0); P[g].level = 0; P[g].next = Now(); }
    }
    P[g].isper = per; P[g].ishigh = high;
}
/* One of these lines up or down. On a Pi 3 or 4 by the chip's own register, which Linux gives to the group gpio: of 10,000 pulses in real-time the worst
   was then 0.8 us too long, and 16 when Linux was asked each time. The line is ours all the same: Linux gave it in OsPinSet */
static volatile uint32_t *Reg;
static void Quick(int g, int v) { if(Reg && Fd[g] >= 0) Reg[v ? 7 : 10] = 1u << g; else OsPinPut(g, v); }
static void *Pulses(void *x) {
    int real = 0, set = 0, m; cpu_set_t was, but;
    if(Pi && Pi < 5 && (m = open("/dev/gpiomem", O_RDWR | O_SYNC | O_CLOEXEC)) >= 0) { void *r = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, m, 0); if(r != MAP_FAILED) Reg = r; close(m); }
    (void)x; setpriority_self(-15); prctl(PR_SET_TIMERSLACK, 1000); Turn(200000);      /* (with four busy processors too, 300 of 300 pulses right, and none 5 us late; kept off the first processor, or with long turns, it is worse) */
    for(;;) {
        uint32_t seen = Wanted; int any = 0, fast = 0;
        for(int g = 0; g < N; g++) { Apply(g); any |= P[g].soft; fast |= P[g].soft && P[g].isper < 2000000; }
        if(real != (any && !fast)) { 
            if(real) Real(0);
            if(set) sched_setaffinity(0, sizeof(was), &was);
            set = 0; real = any && !fast && Real(15);
            if(!real) Turn(200000);
            else if(!sched_getaffinity(0, sizeof(was), &was)) { but = was; CPU_CLR(0, &but); set = CPU_COUNT(&but) && !sched_setaffinity(0, sizeof(but), &but); }      /* (not the first processor: the Pi's interrupts are there, and made one pulse in a hundred 50 to 150 us too long) */
        }      /* (a fast one waits by the clock all the time, and would leave others nothing) */
        OsWake(&Done);
        if(!any) { OsWaitFor(&Wanted, seen, -1); continue; }
        while(Wanted == seen) {                 /* the lines without a machine: a sleep until just before the next change, and the rest by the clock */
            int f = -1; uint64_t t, now = Now();
            for(int g = 0; g < N; g++) if(P[g].soft && (f < 0 || P[g].next < P[f].next)) f = g;
            t = P[f].next;
            if(t > now + 3000000) { OsWaitFor(&Wanted, seen, (int)((t - now) / 1000000) - 2); continue; }
            int early = P[f].level && P[f].isper >= 2000000 ? 500000 : 150000;       /* (at rest Linux may wake it 150 us late: a servo's pulse must end in time) */
            if(t > now + early + 50000) { struct timespec s = {0, (long)(t - now - early)}; nanosleep(&s, NULL); }
            while(Now() < t) RELAX();
            if(P[f].ishigh == 0 || P[f].ishigh >= P[f].isper) { if(P[f].level != (P[f].ishigh != 0)) Quick(f, P[f].level = P[f].ishigh != 0); P[f].next = t + P[f].isper; continue; }
            P[f].level = !P[f].level; now = Now(); Quick(f, P[f].level);
            if(P[f].isper >= 2000000) {         /* slow, as a servo's: how long it is high matters, not when. One that begins late ends late too */
                if(P[f].level) { P[f].rise = t; P[f].next = now + P[f].ishigh; }
                else if((P[f].next = P[f].rise + P[f].isper) < now) P[f].next = now + P[f].isper - P[f].ishigh;
                continue;
            }
            P[f].next = t + (P[f].level ? P[f].ishigh : P[f].isper - P[f].ishigh);
            if(P[f].next + 20 * P[f].isper < Now()) P[f].next = Now();       /* (the computer was busy: not all of it again) */
        }
    }
    return NULL;
}
const char *OsPwmCan(int g, uint64_t per) {
    const char *o = Others(g);
    if(o) return o;
    if(Chip < 0) return "this user may not use the pins: see the group gpio in the guide";
    if(Kernel(g) && K[g].hard) return !access("/proc/asound/Headphones", F_OK) ? "the headphone socket has to be off for it: see the guide" : per < 1000 ? "the hardware can do up to 1 MHz" : NULL;
    if(Fd[g] < 0 && !P[g].isper && !Kernel(g)) {                /* (the pulses are made later, by a thread, which cannot say it) */
        struct gpio_v2_line_info l; static char m[80]; memset(&l, 0, sizeof(l)); l.offset = g;
        if(!ioctl(Chip, GPIO_V2_GET_LINEINFO_IOCTL, &l) && l.flags & GPIO_V2_LINE_FLAG_USED) { snprintf(m, sizeof(m), "Linux has the pin in use (%.31s)", *l.consumer ? l.consumer : "by another program"); return m; }
    }
#ifdef PIO
    if(Pio()) { int n = 0; for(int i = 0; i < N; i++) n += P[i].per != 0 && i != g; if(n < 4) return per < 45 ? "that is too fast" : NULL; }
#endif
    return per < 50000 ? (Pi == 5 ? "a fifth output can only do up to 20 kHz" : "this Raspberry Pi can only do up to 20 kHz") : NULL;
}
void OsPwm(int g, uint64_t per, uint64_t high) {                /* per 0: off, and done when this returns */
    uint32_t d = Done;
    if(!per && !P[g].per && !P[g].isper) return;
    if(!PwmThread) { PwmThread = 1; for(int i = 0; i < N; i++) P[i].sm = -1; OsThread(Pulses, NULL); }
    P[g].per = per; P[g].high = high; ORDER();
    OsWake(&Wanted);
    if(!per) for(int i = 0; i < 100 && P[g].isper; i++) { OsWaitFor(&Done, d, 5); d = Done; }
}
const char *OsPulses(int g, const uint8_t *p, int n, int a, int b, int c) {      /* n bytes, each its lowest bit first: a bit is high for a, or a + b, and then low; in 50 ns */
#ifdef PIO
    const char *why = NULL; int i; uint32_t *w;
    if(!Pio()) return Pi == 5 ? "/dev/pio0 is not there, or not for this user" : "the lamps need a Raspberry Pi 5";
    if((w = malloc(n * 4)) == NULL) return "no memory";
    for(i = 0; i < n; i++) w[i] = p[i];
    pthread_mutex_lock(&PioLock);
    if((i = Claim()) < 0) why = "PWM has all of the Raspberry Pi's pulse machines";
    else {
        const uint16_t code[4] = {0x6021 | (c - 1) << 8, 0x1023 | (a - 1) << 8, 0x1000 | (b - 1) << 8, 0xA042 | (b - 1) << 8};
            /* bit: out x, 1 side 0 | jmp !x, off side 1 | jmp bit side 1 | off: nop side 0 */
        struct rp1_pio_sm_config_xfer_args x = {i, RP1_PIO_DIR_TO_SM, 4096, 2}; struct rp1_gpio_set_function_args back = {g, 5};
        LampAt = Program(code, 4);
        if(LampAt < 0 || !Machine(i, g, LampAt, 4, 10 << 16, 0, 1u << 17 | 8u << 25 | 1u << 30, 1) || ioctl(PioFd, PIO_IOC_SM_CONFIG_XFER, &x) < 0) why = "the Raspberry Pi's pulse machine refused";
        else {
            uint64_t end = Now() + (uint64_t)n * 8 * (a + b + c) * 50;
            Run(i, 1);
            for(int at = 0; at < n * 4 && !why; at += 4096) {
                struct rp1_pio_sm_xfer_data_args d = {i, RP1_PIO_DIR_TO_SM, (uint16_t)(n * 4 - at < 4096 ? n * 4 - at : 4096), 0, (uint8_t *)w + at};
                if(ioctl(PioFd, PIO_IOC_SM_XFER_DATA, &d) < 0) why = "the Raspberry Pi's pulse machine stopped";
            }
            /* Linux has only taken the bytes: they go out at their own pace */
            while(Now() < end) { uint64_t t = end - Now(); if(t < 1u << 31) usleep((unsigned)(t / 1000) + 1); }
            for(int k = 0; k < 200; k++) { struct rp1_pio_sm_fifo_state_args f = {.sm = i, .tx = 1}; if(ioctl(PioFd, PIO_IOC_SM_FIFO_STATE, &f) < 0 || f.empty) break; usleep(100); }
            usleep(100);
            Run(i, 0);
        }
        ioctl(PioFd, PIO_IOC_GPIO_SET_FUNCTION, &back);        /* (the line's own output again) */
        if(LampAt >= 0) Unprogram(LampAt, 4);
        Unclaim(i);
    }
    pthread_mutex_unlock(&PioLock); free(w);
    return why;
#else
    (void)g; (void)p; (void)n; (void)a; (void)b; (void)c;
    return "the lamps need a Raspberry Pi 5";
#endif
}

/* ---- Linux's own I2C and SPI, where they are switched on: bus 0 is the CMM2's I2C and SPI, 1 its I2C2 and SPI2 ---- */
static int I2cFd[2] = {-1, -1}, SpiFd[2][2] = {{-1, -1}, {-1, -1}}, SpiMode[2]; static uint32_t I2cLate[2];
static int Opened(int *f, const char *dev, const char **why) {
    *why = NULL;
    if(*f >= 0) close(*f);
    *f = open(dev, O_RDWR | O_CLOEXEC);
    if(*f < 0 && errno != ENOENT) *why = errno == EACCES ? "this user may not use it: see the groups i2c and spi in the guide" : strerror(errno);
    return *f >= 0;
}
int OsI2cOpen(int bus, const char **why) { I2cLate[bus] = 0; return Opened(&I2cFd[bus], bus ? "/dev/i2c-0" : "/dev/i2c-1", why); }
void OsI2cClose(int bus) { if(I2cFd[bus] >= 0) close(I2cFd[bus]); I2cFd[bus] = -1; }
int OsI2cXfer(int bus, int addr, const uint8_t *w, int wn, uint8_t *r, int rn, uint32_t timeout) {        /* written, then read after a repeated start; neither: is it there. 0, 1 no answer, 2 too late */
    struct i2c_msg m[2]; struct i2c_rdwr_ioctl_data d = {m, 0}; uint8_t one;
    if(!timeout) timeout = 1000;
    if(timeout != I2cLate[bus]) { ioctl(I2cFd[bus], I2C_TIMEOUT, (unsigned long)(timeout + 9) / 10); ioctl(I2cFd[bus], I2C_RETRIES, 0ul); I2cLate[bus] = timeout; }
    if(wn || !rn) m[d.nmsgs++] = (struct i2c_msg){addr, 0, wn, (uint8_t *)w};
    if(rn) m[d.nmsgs++] = (struct i2c_msg){addr, I2C_M_RD, rn, r};
    if(ioctl(I2cFd[bus], I2C_RDWR, &d) >= 0) return 0;
    if(!wn && !rn && (errno == EOPNOTSUPP || errno == EINVAL)) {               /* (this one cannot send an address alone: a byte is read) */
        m[0] = (struct i2c_msg){addr, I2C_M_RD, 1, &one}; d.nmsgs = 1;
        if(ioctl(I2cFd[bus], I2C_RDWR, &d) >= 0) return 0;
    }
    return errno == ETIMEDOUT ? 2 : 1;
}
/* Linux makes a select line low while it sends, and cannot be told not to: so it sends by the line that the program has low, else by one that the program does not use */
static int SendBy(int bus, int *keep) {
    *keep = 0;
    if(bus) return 0;
    for(int k = 0; k < 2; k++) if(CsFd[k] >= 0 && CsLow[k]) { *keep = 1; return k; }
    return CsFd[0] < 0 ? 0 : CsFd[1] < 0 && SpiFd[0][1] >= 0 ? 1 : -1;
}
static void SpiModeIs(int bus, int mode) {      /* the clock takes its level at rest only when something is sent: here, and not with the program's first byte */
    uint32_t m = mode; uint8_t ff = 0xFF; int keep, k = SendBy(bus, &keep), was = SpiMode[bus];
    for(int i = 0; i < 2; i++) {
        if(SpiFd[bus][i] < 0) continue;
        ioctl(SpiFd[bus][i], SPI_IOC_WR_MODE32, &m);           /* (which makes the select line high) */
        if(!bus && CsFd[i] >= 0 && CsLow[i]) { CsLow[i] = 0; Select(i, 0); }
    }
    SpiMode[bus] = mode;
    if((mode ^ was) & 2) SpiSend(SpiFd[bus][k < 0 ? 0 : k], &ff, NULL, 1, 1000000, keep);
}
int OsSpiOpen(int bus, int mode, const char **why) {
    const char *no;
    if(!Opened(&SpiFd[bus][0], bus ? "/dev/spidev1.0" : "/dev/spidev0.0", why)) return 0;
    Opened(&SpiFd[bus][1], bus ? "/dev/spidev1.1" : "/dev/spidev0.1", &no);
    SpiModeIs(bus, mode);
    return 1;
}
void OsSpiClose(int bus) {
    if(SpiFd[bus][0] < 0) return;
    SpiModeIs(bus, 0);                          /* (the clock low, as the next to use it expects) */
    for(int i = 0; i < 2; i++) { if(SpiFd[bus][i] >= 0) close(SpiFd[bus][i]); SpiFd[bus][i] = -1; }
}
int OsSpiXfer(int bus, uint32_t hz, const uint8_t *t, uint8_t *r, int n, const char **why) {
    int keep, k = SendBy(bus, &keep);
    *why = NULL;
    if(k < 0) *why = "Linux's needs pin 24 or 26 low while it sends, when a program has both (see spi0-0cs in the guide)";
    else if(!SpiSend(SpiFd[bus][k], t, r, n, hz, keep)) *why = strerror(errno);
    return !*why;
}

int OsTemperature(double *t) { char b[32]; if(!Text("/sys/class/thermal/thermal_zone0/temp", b, sizeof(b))) return 0; *t = atoi(b) / 1000.0; return 1; }
void OsPinsEnd(void) {                          /* MMBasic ends: every pin an input again */
    if(Pi <= 0) return;
    Ending = 1;                                 /* (a program may still be running when it is ended from outside) */
    for(int g = 0; g < N; g++) if(P[g].per) OsPwm(g, 0, 0);
    for(int g = 0; g < N; g++) OsPinSet(g, OSPIN_FREE, 0, 0, 0);
}
