/* The CMM2's connector, for its own source: pins, the counting inputs, PWM, I2C and SPI, by the calls of ST's library that it makes for them.
   On Windows, and on a computer with Linux that has no such connector, there is nothing there: an input reads as pulled up, an output as what
   was written, and nothing answers on the buses. On a Raspberry Pi (lin/os_pins.c) a pin is the one in the same place on its connector: the CMM2
   has the same 40 pins, with the same functions in the same places as far as its chip allows. Linux's own drivers do I2C and SPI if they are
   switched on, or the two are made here, by the pins. */
#include "main.h"
#include "Hardware_Includes.h"
#include "os.h"
#include "hw.h"
#include "dht.h"
extern void error(char *msg, ...);
extern int64_t ExtInp(int pin);
extern void HAL_GPIO_EXTI_Callback(uint16_t bits);
extern I2C_HandleTypeDef hi2c1, hi2c4;
extern SPI_HandleTypeDef hspi1, hspi2;

static int Is, Pi;                              /* 0, or which Raspberry Pi this is; and the same, from when its pins may be used */
static const int8_t GpioOf[41] = {-1, -1, -1, 2, -1, 3, -1, 4, 14, -1, 15, 17, 18, 27, -1, 22, 23, -1, 24, 10, -1, 9, 25, 11, 8, -1, 7, 0, 1, 5, -1, 6, 12, 13, -1, 19, 16, 26, 20, -1, 21};
#define PORTS 11
#define PORT(p) (((uint32_t)(uintptr_t)(p) - (uint32_t)GPIOA_BASE) >> 10)
static int8_t Line[PORTS][16];                  /* the Pi's GPIO of a CMM2 port's bit, -1: none */
static uint8_t PinOf[28];
static struct { GPIO_TypeDef *port; uint16_t bit; uint8_t mode, pull, edges; } G[28];          /* the lines that are ours; port NULL: not taken */
static uint16_t Held[PORTS], Out[PORTS];        /* the bits of each port that have a line of ours, and those that are outputs */
#define TYPE_OD 0x10u
#define MODE_IT 0x10000u
#define MODE_RISE 0x100000u
#define MODE_FALL 0x200000u

int WinPinsThere(void) { return Pi; }
void WinExact(int on) { if(Pi) OsExact(on); }
struct s_PinDef *WinPinDef(const struct s_PinDef *def) {        /* the connector's pins: on a Pi they end at 40, and none is analogue */
    static struct s_PinDef t[NBRPINS + 1];
    Is = OsPins(); Pi = 0;
    memset(Line, -1, sizeof(Line));
    if(!Is) return (struct s_PinDef *)def;
    for(int i = 0; i <= NBRPINS; i++) {
        t[i] = def[i];
        if(i > 40) { t[i].mode = PUNUSED; t[i].ADC = NULL; continue; }
        t[i].mode &= ~ANALOG_IN; t[i].ADC = NULL;
        if(GpioOf[i] >= 0) { Line[PORT(def[i].sfr)][__builtin_ctz(def[i].bitnbr)] = GpioOf[i]; PinOf[GpioOf[i]] = i; }
    }
    Line[PORT(def[IRPIN].sfr)][__builtin_ctz(def[IRPIN].bitnbr)] = GpioOf[32];      /* (IR's, 41 on a CMM2) */
    return t;
}
void WinPinsGo(void) { Pi = Is; }               /* (not before initExtIO: the start sets up every device of the CMM2's, used or not) */
static void Trouble(int gpio, const char *why) { if(Pi) OsExact(-1); if(!WinInISR) error("Pin %: $", PinOf[gpio], why); }

/* the lines. What is not one of ours is only the registers, as on a computer without them */
static void Set(int g, GPIO_TypeDef *p, uint16_t bit, int mode, int pull, int edges) {
    int k = PORT(p); const char *why;
    uint32_t off = WinPrimask;
    if(G[g].port && (G[g].port != p || G[g].bit != bit)) { if(mode != OSPIN_FREE) Trouble(g, "it is in use"); return; }
    if(mode == OSPIN_FREE && !G[g].port) return;
    if(G[g].port && G[g].mode == mode && G[g].pull == pull && G[g].edges == edges) return;
    __disable_irq();
    why = OsPinSet(g, mode, pull, (p->ODR & bit) != 0, edges);
    if(why == NULL) {
        if(mode == OSPIN_FREE) { G[g].port = NULL; Held[k] &= ~bit; Out[k] &= ~bit; }
        else {
            G[g].port = p; G[g].bit = bit; G[g].mode = mode; G[g].pull = pull; G[g].edges = edges;
            Held[k] |= bit;
            if(mode == OSPIN_IN) Out[k] &= ~bit; else Out[k] |= bit;
        }
    }
    if(!off) __enable_irq();
    if(why) Trouble(g, why);
}
void WinPins(void *port, uint32_t v) {          /* a write to BSRR: these high, those low */
    GPIO_TypeDef *p = port; int k = PORT(p); uint32_t hi = v & 0xFFFF, lo = v >> 16 & ~hi, m;
    __atomic_fetch_or(&p->ODR, hi, __ATOMIC_RELAXED); __atomic_fetch_and(&p->ODR, ~lo, __ATOMIC_RELAXED);
    __atomic_fetch_or(&p->IDR, hi, __ATOMIC_RELAXED); __atomic_fetch_and(&p->IDR, ~lo, __ATOMIC_RELAXED);
    if(!Pi) return;
    for(m = (hi | lo) & Out[k]; m; m &= m - 1) { int b = __builtin_ctz(m); OsPinPut(Line[k][b], hi >> b & 1); }
}
void WinPinsNot(void *port, uint32_t bits) {    /* these changed over */
    uint32_t o = ((GPIO_TypeDef *)port)->ODR;
    WinPins(port, (~o & bits) | (o & bits) << 16);
}
uint32_t WinPinsIn(void *port, uint32_t bits) {
    GPIO_TypeDef *p = port; uint32_t v = p->IDR & bits, m;
    if(Pi) for(m = bits & Held[PORT(p)]; m; m &= m - 1) { int b = __builtin_ctz(m); if(OsPinGet(Line[PORT(p)][b])) v |= 1u << b; else v &= ~(1u << b); }
    return v;
}
GPIO_PinState HAL_GPIO_ReadPin(const GPIO_TypeDef *p, uint16_t pin) { return WinPinsIn((void *)p, pin) ? GPIO_PIN_SET : GPIO_PIN_RESET; }
void HAL_GPIO_WritePin(GPIO_TypeDef *p, uint16_t pin, GPIO_PinState s) { WinPins(p, s ? pin : (uint32_t)pin << 16); }

void WinPinPull(void *port, uint32_t bit, int pull) {           /* an open line's (0 none, 1 up, 2 down) */
    int l = Pi ? Line[PORT(port)][__builtin_ctz(bit)] : -1;
    if(l >= 0 && G[l].port && G[l].mode == OSPIN_DRAIN) Set(l, port, bit, OSPIN_DRAIN, pull == 1 ? OSPIN_UP : pull == 2 ? OSPIN_DOWN : OSPIN_FLOAT, 0);
}
/* one-wire: the line open, with the Pi's own pull-up besides the resistor (one sensor on a short wire does with that alone). So that it
   does not fall between two commands it is kept, and when it is new it is high for a while before a reset: a sensor takes a low line for one */
static int Wired(int pin) { int l = Pi ? Line[PORT(PinDef[pin].sfr)][__builtin_ctz(PinDef[pin].bitnbr)] : -1; return l >= 0 && G[l].port && G[l].mode == OSPIN_DRAIN && G[l].pull == OSPIN_UP; }
void WinWire(int pin) {
    if(Wired(pin)) return;
    PinSetBit(pin, ODCSET); if(!Pi) return;
    WinPinPull(PinDef[pin].sfr, PinDef[pin].bitnbr, 1); uSec(1000);
}
void WinWireFree(int pin) { if(!Wired(pin) || ExtCurrentConfig[pin] != EXT_NOT_CONFIG) ExtCfg(pin, EXT_NOT_CONFIG, 0); }
void WinWireAt(int us) { static uint64_t t; if(us) while(OsMicros() < t + us) {} else t = OsMicros(); }      /* 0: from now; else until then */
int WinDht(int pin, long long *bits) {          /* a DHT's answer, from when the pin was let go; 0: none, or not to be made out */
    static Dht d; uint64_t from = OsMicros(), r; int g = GpioOf[pin], x = 0, y, over = 0;
    DhtBegin(&d);
    while(!over && x < 12000) { int l = OsPinGet(g); y = OsMicros() - from; over = DhtLook(&d, x, l, y); x = y; }
    if(!DhtRead(&d, &r)) return 0;
    *bits = r;
    return 1;
}

/* ---- PWM: what the two timers' registers ask for, looked at each millisecond ---- */
extern TIM_HandleTypeDef htim3, htim8;
static struct { TIM_TypeDef *t; uint8_t pin, ch, on, ran; uint64_t per, high; } W[] = {
    {TIM3, PWM_CH1_PIN, 0}, {TIM3, PWM_CH2_PIN, 1}, {TIM3, PWM_CH3_PIN, 2}, {TIM8, PWM_CH4_PIN, 0}, {TIM8, PWM_CH5_PIN, 1},
};
#define NW (sizeof(W) / sizeof(W[0]))
static void PwmWants(unsigned i, uint64_t *per, uint64_t *high) {       /* in nanoseconds: a cycle, and how long of it the pin is high */
    TIM_TypeDef *t = W[i].t; uint64_t top = (uint64_t)t->ARR + 1, ccr = (&t->CCR1)[W[i].ch];
    uint64_t n = top * (t->PSC + 1) * (t->CR1 & TIM_CR1_CMS ? 2 : 1);
    if(ccr > top) ccr = top;
    if(t->CCER & (2u << W[i].ch * 4)) ccr = top - ccr;          /* (low for its time, then high) */
    *per = n * 1000 / 240; *high = *per * ccr / top;
}
static void PwmLook(void) {
    for(unsigned i = 0; i < NW; i++) {
        uint64_t per, high;
        if(!W[i].on) { if(W[i].ran) { OsPwm(GpioOf[W[i].pin], 0, 0); W[i].ran = 0; } continue; }
        PwmWants(i, &per, &high);
        if(W[i].ran && per == W[i].per && high == W[i].high) continue;
        W[i].per = per; W[i].high = high; W[i].ran = 1;
        OsPwm(GpioOf[W[i].pin], per, high);
    }
}
static int PwmOf(TIM_HandleTypeDef *h, uint32_t ch) { for(unsigned i = 0; i < NW; i++) if(W[i].t == h->Instance && W[i].ch == ch / 4) return i; return -1; }
HAL_StatusTypeDef HAL_TIM_PWM_ConfigChannel(TIM_HandleTypeDef *h, const TIM_OC_InitTypeDef *o, uint32_t ch) {
    TIM_TypeDef *t = h->Instance; uint32_t k = ch / 4; int i = PwmOf(h, ch); const char *why; uint64_t per, high;
    (&t->CCR1)[k] = o->Pulse;
    t->CCER = (t->CCER & ~(2u << k * 4)) | (o->OCPolarity ? 2u << k * 4 : 0);
    t->CR1 = (t->CR1 & ~TIM_CR1_CMS) | (h->Init.CounterMode & TIM_CR1_CMS);
    if(!Pi || i < 0) return HAL_OK;
    PwmWants(i, &per, &high);
    if((why = OsPwmCan(GpioOf[W[i].pin], per)) != NULL) { ExtCfg(W[i].pin, EXT_NOT_CONFIG, 0); error("PWM: $", why); }
    return HAL_OK;
}
HAL_StatusTypeDef HAL_TIM_PWM_Start(TIM_HandleTypeDef *h, uint32_t ch) { int i = PwmOf(h, ch); if(Pi && i >= 0) W[i].on = 1; return HAL_OK; }
HAL_StatusTypeDef HAL_TIM_PWM_Stop(TIM_HandleTypeDef *h, uint32_t ch) {
    int i = PwmOf(h, ch); uint32_t off = WinPrimask;
    if(!Pi || i < 0 || !W[i].on) return HAL_OK;
    __disable_irq();
    W[i].on = 0; W[i].ran = 0; OsPwm(GpioOf[W[i].pin], 0, 0);   /* (it is an input again when this returns) */
    if(!off) __enable_irq();
    return HAL_OK;
}

void HAL_GPIO_Init(GPIO_TypeDef *p, const GPIO_InitTypeDef *g) {
    if((g->Mode & 3) == 1) p->IDR = (p->IDR & ~g->Pin) | (p->ODR & g->Pin);
    else if(g->Pull == GPIO_PULLDOWN) p->IDR &= ~g->Pin; else p->IDR |= g->Pin;
    GPIOF->IDR &= ~(1u << 9);                   /* wired to ground, as a G2's and a G3's */
    if(!Pi || PORT(p) >= PORTS) return;
    for(uint32_t m = g->Pin & 0xFFFF; m; m &= m - 1) {
        int b = __builtin_ctz(m), l = Line[PORT(p)][b], pull = g->Pull == GPIO_PULLUP ? OSPIN_UP : g->Pull == GPIO_PULLDOWN ? OSPIN_DOWN : OSPIN_FLOAT;
        if(l < 0) continue;
        switch(g->Mode & 3) {
            case 0: Set(l, p, 1u << b, OSPIN_IN, pull, g->Mode & MODE_IT ? (g->Mode & MODE_RISE ? OSPIN_RISE : 0) | (g->Mode & MODE_FALL ? OSPIN_FALL : 0) : 0); break;
            case 1: Set(l, p, 1u << b, g->Mode & TYPE_OD ? OSPIN_DRAIN : OSPIN_OUT, pull, 0); break;
            default: Set(l, p, 1u << b, OSPIN_FREE, 0, 0);      /* (not set up, or a timer's or a bus's) */
        }
    }
}

/* ---- the counting inputs, and the pins with interrupts ---- */
extern TIM_HandleTypeDef htim2;
void WinPinEdges(void) {                        /* in the interrupts' place: what Linux has seen change */
    OsEdge e;
    OsPinNews = 0; __sync_synchronize();
    while(OsPinEdge(&e)) {
        if(!G[e.gpio].port) continue;
        if(e.gpio == GpioOf[COUNT5]) { for(int n = e.n; n > 0; n--) WinCount5(); continue; }
        WinBack = OsMicros() - e.at;            /* (the clock its routine reads is that of when it happened) */
        if((int64_t)WinBack < 0) WinBack = 0;
        for(int n = e.n; n > 0; n--) HAL_GPIO_EXTI_Callback(G[e.gpio].bit);
        WinBack = 0;
    }
}
void WinCountStart(int on) {                    /* pin 18, whose edges a timer counts on the CMM2 */
    const struct s_PinDef *d = &PinDef[COUNT5];
    if(Pi) Set(GpioOf[COUNT5], d->sfr, d->bitnbr, on ? OSPIN_IN : OSPIN_FREE, on ? OSPIN_DOWN : 0, on ? OSPIN_RISE : 0);
}
/* a pin with an interrupt, as check_interrupt sees it after each statement: by its edges, as asking Linux takes a hundred times a statement's
   time. A pulse that came and went since the last look, a moment ago, is seen too, as the CMM2 would have */
int64_t WinPinNow(int pin) {
    static struct { uint32_t seen, at; uint8_t was; } P[41];
    int g = Pi && pin <= 40 ? GpioOf[pin] : -1, now; uint32_t n, tick = HAL_GetTick();
    if(g < 0 || !G[g].port || G[g].mode != OSPIN_IN) return ExtInp(pin);
    if(G[g].edges != (OSPIN_RISE | OSPIN_FALL | OSPIN_QUIET)) {
        Set(g, G[g].port, G[g].bit, OSPIN_IN, G[g].pull, OSPIN_RISE | OSPIN_FALL | OSPIN_QUIET);
        OsPinLevel(g, &P[pin].seen); P[pin].was = OsPinGet(g); P[pin].at = tick;
        return P[pin].was;
    }
    now = OsPinLevel(g, &n);
    if(n != P[pin].seen) {
        if(n - P[pin].seen >= 2 && now == P[pin].was && tick - P[pin].at <= 1) { P[pin].seen = n - 1; P[pin].at = tick; return P[pin].was = !now; }
        P[pin].seen = n;
    }
    P[pin].at = tick;
    return P[pin].was = now;
}
void WinPinTick(void) { if(!Pi) return; if(OsPinNews) WinPinEdges(); PwmLook(); }

/* ---- the buses made by hand: open lines for I2C, plain ones for SPI ---- */
static uint64_t Ns(void) { return (uint64_t)OsCounter() * 1000 / (uint64_t)(OsCounterRate() / 1000000); }
static void Till(uint64_t t) { while(Ns() < t) WinPause(); }
typedef struct { void *h; uint8_t sda, scl; int open; long half; uint64_t next; const char *why; uint8_t *q; int qn, qaddr; } I2c;      /* open: 1 by hand, 2 Linux's */
static I2c B[2] = {{&hi2c1, P_I2C_SDA, P_I2C_SCL}, {&hi2c4, P_I2C2_SDA, P_I2C2_SCL}};
static I2c *Bus(void *h) { return h == &hi2c1 ? &B[0] : h == &hi2c4 ? &B[1] : NULL; }
static void Beat(I2c *b) { Till(b->next); b->next = Ns() + b->half; }
static int SclUp(I2c *b, uint64_t end) {        /* let go, and it is up: a device may hold it for a while */
    OsPinPut(GpioOf[b->scl], 1);
    while(!OsPinGet(GpioOf[b->scl])) if(OsMicros() > end) return 0;
    return 1;
}
static int BitOut(I2c *b, int v, uint64_t end) {
    OsPinPut(GpioOf[b->sda], v); Beat(b);
    if(!SclUp(b, end)) return 0;
    Beat(b); OsPinPut(GpioOf[b->scl], 0);
    return 1;
}
static int BitIn(I2c *b, uint64_t end) {
    int v;
    OsPinPut(GpioOf[b->sda], 1); Beat(b);
    if(!SclUp(b, end)) return -1;
    Beat(b); v = OsPinGet(GpioOf[b->sda]); OsPinPut(GpioOf[b->scl], 0);
    return v;
}
static void Stop(I2c *b) { uint64_t end = OsMicros() + 25000; OsPinPut(GpioOf[b->sda], 0); Beat(b); SclUp(b, end); Beat(b); OsPinPut(GpioOf[b->sda], 1); Beat(b); }
static int HandI2c(I2c *b, int again, int addr8, uint8_t *buf, int n, int rd, int hold, uint64_t end) {
    int i, k, v;
    b->next = 0;
    if(again) { OsPinPut(GpioOf[b->sda], 1); Beat(b); if(!SclUp(b, end)) return 2; Beat(b); }
    else while(!OsPinGet(GpioOf[b->sda]) || !OsPinGet(GpioOf[b->scl])) if(OsMicros() > end) return 2;
    b->next = Ns() + b->half; OsPinPut(GpioOf[b->sda], 0); Beat(b); OsPinPut(GpioOf[b->scl], 0);
    for(i = -1; i < n; i++) {
        if(rd && i >= 0) {
            for(k = v = 0; k < 8; k++) { int c = BitIn(b, end); if(c < 0) { Stop(b); return 2; } v = v << 1 | c; }
            buf[i] = v;
            if(!BitOut(b, i == n - 1, end)) { Stop(b); return 2; }
            continue;
        }
        v = i < 0 ? (addr8 & 0xFE) | rd : buf[i];
        for(k = 7; k >= 0; k--) if(!BitOut(b, v >> k & 1, end)) { Stop(b); return 2; }
        if((k = BitIn(b, end)) != 0) { Stop(b); return k < 0 ? 2 : 1; }
    }
    if(!hold) Stop(b);
    return 0;
}
static int LinuxI2c(I2c *b, int addr8, uint8_t *buf, int n, int rd, int hold, uint32_t timeout) {
    /* Linux does a whole exchange at once: what is to be followed by a repeated start waits here for it */
    int k = b == &B[1], r;
    if(hold && !rd) {
        uint8_t *q = realloc(b->q, n + 1);
        if(!q) return 1;
        memcpy(q, buf, n); b->q = q; b->qn = n; b->qaddr = addr8 >> 1;
        return OsI2cXfer(k, addr8 >> 1, NULL, 0, NULL, 0, timeout) ? 1 : 0;           /* (is anyone there at all) */
    }
    if(b->q && b->qaddr == addr8 >> 1 && rd) { r = OsI2cXfer(k, addr8 >> 1, b->q, b->qn, buf, n, timeout); free(b->q); b->q = NULL; return r; }
    if(b->q) { OsI2cXfer(k, b->qaddr, b->q, b->qn, NULL, 0, timeout); free(b->q); b->q = NULL; }
    return rd ? OsI2cXfer(k, addr8 >> 1, NULL, 0, buf, n, timeout) : OsI2cXfer(k, addr8 >> 1, buf, n, NULL, 0, timeout);
}
int WinI2c(void *h, int *held, uint16_t addr8, uint8_t *buf, int n, int rd, int hold, uint32_t timeout) {      /* I2C.c's i2c_transfer: 0 done, 1 no answer, 2 too late */
    I2c *b = Bus(h); int r = 1;
    if(b && b->open == 2) r = LinuxI2c(b, addr8, buf, n, rd, hold, timeout);
    else if(b && b->open == 1) r = HandI2c(b, *held, addr8, buf, n, rd, hold, OsMicros() + (timeout ? timeout * 1000ull : 1000000));
    *held = r == 0 && hold;
    return r;
}
void WinI2cRelease(void *h, int *held) {
    I2c *b = Bus(h);
    if(b && b->open == 1 && *held) { b->next = 0; Stop(b); }
    if(b && b->q) { OsI2cXfer(b == &B[1], b->qaddr, b->q, b->qn, NULL, 0, 100); free(b->q); b->q = NULL; }
    *held = 0;
}
static void Lines(int pin, int mode, int pull, int level) {
    const struct s_PinDef *d = &PinDef[pin];
    if(level) d->sfr->ODR |= d->bitnbr; else d->sfr->ODR &= ~d->bitnbr;
    Set(GpioOf[pin], d->sfr, d->bitnbr, mode, pull, 0);
}
HAL_StatusTypeDef HAL_I2C_DeInit(I2C_HandleTypeDef *h) {
    I2c *b = Bus(h);
    if(!Pi || !b || !b->open) return HAL_OK;
    if(b->open == 2) OsI2cClose(b == &B[1]); else { Lines(b->sda, OSPIN_FREE, 0, 0); Lines(b->scl, OSPIN_FREE, 0, 0); }
    b->open = 0;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_I2C_Init(I2C_HandleTypeDef *h) {
    I2c *b = Bus(h); const char *why = NULL;
    if(!Pi || !b) return HAL_OK;
    HAL_I2C_DeInit(h);
    if(OsI2cOpen(b == &B[1], &why)) { b->open = 2; return HAL_OK; }
    if(why) error("I2C: $", why);
    Lines(b->sda, OSPIN_DRAIN, OSPIN_UP, 1); Lines(b->scl, OSPIN_DRAIN, OSPIN_UP, 1);
    b->half = h->Init.Timing == 0x10707DBC ? 5000 : h->Init.Timing == 0x00602173 ? 1250 : 500;     /* (i2c_enable's 100, 400 and 1000 kHz) */
    b->open = 1;
    for(int i = 0; i < 9 && !OsPinGet(GpioOf[b->sda]); i++) { OsPinPut(GpioOf[b->scl], 0); uSec(5); OsPinPut(GpioOf[b->scl], 1); uSec(5); }         /* a device in the middle of an answer */
    return HAL_OK;
}
HAL_StatusTypeDef HAL_I2C_Master_Transmit(I2C_HandleTypeDef *h, uint16_t a, uint8_t *d, uint16_t n, uint32_t t) { int held = 0; return Pi && WinI2c(h, &held, a, d, n, 0, 0, t) == 0 ? HAL_OK : HAL_ERROR; }
HAL_StatusTypeDef HAL_I2C_Master_Receive(I2C_HandleTypeDef *h, uint16_t a, uint8_t *d, uint16_t n, uint32_t t) { int held = 0; return Pi && WinI2c(h, &held, a, d, n, 1, 0, t) == 0 ? HAL_OK : HAL_ERROR; }
HAL_StatusTypeDef HAL_I2C_IsDeviceReady(I2C_HandleTypeDef *h, uint16_t a, uint32_t n, uint32_t t) {
    I2c *b = Bus(h);
    if(!Pi || !b || !b->open) return HAL_ERROR;
    while(n--) if((b->open == 2 ? OsI2cXfer(b == &B[1], a >> 1, NULL, 0, NULL, 0, t) : HandI2c(b, 0, a, NULL, 0, 0, 0, OsMicros() + 25000)) == 0) return HAL_OK;
    return HAL_ERROR;
}
/* (a controller's or a mouse's, each 20 ms from the tick: done at once) */
HAL_StatusTypeDef HAL_I2C_Master_Transmit_IT(I2C_HandleTypeDef *h, uint16_t a, uint8_t *d, uint16_t n) { return HAL_I2C_Master_Transmit(h, a, d, n, 5); }
HAL_StatusTypeDef HAL_I2C_Master_Receive_IT(I2C_HandleTypeDef *h, uint16_t a, uint8_t *d, uint16_t n) { return HAL_I2C_Master_Receive(h, a, d, n, 5); }
HAL_I2C_StateTypeDef HAL_I2C_GetState(const I2C_HandleTypeDef *h) { (void)h; return HAL_I2C_STATE_READY; }

typedef struct { uint8_t out, in, clk; int open, bits, mode; long half; uint32_t hz; } Spi;
static Spi S[2] = {{SPI_OUT_PIN, SPI_INP_PIN, SPI_CLK_PIN}, {SPI2_OUT_PIN, SPI2_INP_PIN, SPI2_CLK_PIN}};
int WinSpiHz;                                   /* what SPI OPEN was asked for */
static Spi *SpiOf(const SPI_HandleTypeDef *h) { return h == &hspi1 ? &S[0] : h == &hspi2 ? &S[1] : NULL; }
static uint32_t HandSpi(Spi *s, uint32_t v) {
    int cpol = s->mode >> 1, cpha = s->mode & 1, clk = GpioOf[s->clk], out = GpioOf[s->out], in = GpioOf[s->in]; uint32_t r = 0; uint64_t t = Ns();
    for(int k = s->bits - 1; k >= 0; k--) {
        if(cpha) OsPinPut(clk, !cpol);
        OsPinPut(out, v >> k & 1); Till(t += s->half);
        OsPinPut(clk, cpha ? cpol : !cpol);
        r = r << 1 | OsPinGet(in); Till(t += s->half);
        if(!cpha) OsPinPut(clk, cpol);
    }
    return r;
}
static HAL_StatusTypeDef SpiDo(const SPI_HandleTypeDef *h, const uint8_t *t, uint8_t *r, uint32_t n) {     /* n words, each of 1, 2 or 4 bytes, the lowest first */
    Spi *s = SpiOf(h); int w = s && s->bits > 16 ? 4 : s && s->bits > 8 ? 2 : 1;
    if(!Pi || !s || !s->open) { if(r) memset(r, 0xFF, n * w); return HAL_OK; }
    if(s->open == 2) {                          /* on the wire the highest first */
        static uint8_t a[4096], b[4096]; int k = s->bits / 8; const char *why;
        for(uint32_t at = 0; at < n;) {
            uint32_t m = n - at > sizeof(a) / k ? sizeof(a) / k : n - at;
            for(uint32_t i = 0; i < m; i++) for(int j = 0; j < k; j++) a[i * k + j] = t ? t[(at + i) * w + k - 1 - j] : 0;
            if(!OsSpiXfer(s == &S[1], s->hz, a, b, m * k, &why)) { if(why) error("SPI: $", why); return HAL_ERROR; }
            if(r) for(uint32_t i = 0; i < m; i++) for(int j = 0; j < w; j++) r[(at + i) * w + j] = j < k ? b[i * k + k - 1 - j] : 0;
            at += m;
        }
        return HAL_OK;
    }
    for(uint32_t i = 0; i < n; i++) {
        uint32_t v = 0;
        if(t) memcpy(&v, t + i * w, w);
        v = HandSpi(s, v);
        if(r) memcpy(r + i * w, &v, w);
    }
    return HAL_OK;
}
HAL_StatusTypeDef HAL_SPI_TransmitReceive(SPI_HandleTypeDef *h, const uint8_t *t, uint8_t *r, uint16_t n, uint32_t to) { (void)to; return SpiDo(h, t, r, n); }
HAL_StatusTypeDef HAL_SPI_Transmit(SPI_HandleTypeDef *h, const uint8_t *t, uint16_t n, uint32_t to) { (void)to; return SpiDo(h, t, NULL, n); }
void WinSpiMany(void *h, uint32_t *d, uint32_t n, int rd) {     /* SPI WRITE's and READ's words, all in one */
    Spi *s = SpiOf(h); int w = s->bits > 16 ? 4 : s->bits > 8 ? 2 : 1; static uint8_t b[8192];
    while(n) {
        uint32_t m = n > sizeof(b) / w ? sizeof(b) / w : n;
        if(!rd) for(uint32_t i = 0; i < m; i++) memcpy(b + i * w, d + i, w);
        SpiDo(h, rd ? NULL : b, rd ? b : NULL, m);
        if(rd) for(uint32_t i = 0; i < m; i++) { d[i] = 0; memcpy(d + i, b + i * w, w); }
        d += m; n -= m;
    }
}
HAL_StatusTypeDef HAL_SPI_DeInit(SPI_HandleTypeDef *h) {
    Spi *s = SpiOf(h);
    if(!Pi || !s || !s->open) return HAL_OK;
    if(s->open == 2) OsSpiClose(s == &S[1]); else { Lines(s->out, OSPIN_FREE, 0, 0); Lines(s->in, OSPIN_FREE, 0, 0); Lines(s->clk, OSPIN_FREE, 0, 0); }
    s->open = 0;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_SPI_Init(SPI_HandleTypeDef *h) {
    Spi *s = SpiOf(h); const char *why = NULL;
    if(!s) return HAL_OK;
    s->bits = h->Init.DataSize + 1; s->mode = (h->Init.CLKPolarity ? 2 : 0) | (h->Init.CLKPhase ? 1 : 0);
    if(!Pi) return HAL_OK;
    s->hz = WinSpiHz > 0 ? WinSpiHz : 100000; s->half = 500000000l / s->hz;
    if(OsSpiOpen(s == &S[1], s->mode, &why)) {
        if(s->bits & 7) { OsSpiClose(s == &S[1]); error("SPI: Linux's sends 8, 16, 24 or 32 bits"); }
        s->open = 2;
        return HAL_OK;
    }
    if(why) error("SPI: $", why);
    Lines(s->out, OSPIN_OUT, OSPIN_FLOAT, 0); Lines(s->in, OSPIN_IN, OSPIN_FLOAT, 0); Lines(s->clk, OSPIN_OUT, OSPIN_FLOAT, s->mode >> 1);
    s->open = 1;
    return HAL_OK;
}

/* ---- WS2812 lamps: their pulses are shorter than Linux's calls ---- */
int WinWs2812(int pin, const uint8_t *p, int n, int t1h, int t1l, int t0h) {        /* 0: no pins here at all */
    const char *why;
    if(!Pi) return 0;
    if((why = OsPulses(GpioOf[pin], p, n, t0h, t1h - t0h, t1l)) != NULL) error("WS2812: $", why);
    return 1;
}
/* IR's 38 kHz, by the clock rather than by waits between the changes */
void WinIrPulses(int pin, int halves) {
    uint64_t t = Ns();
    while(halves--) { WinPinsNot(PinDef[pin].sfr, PinDef[pin].bitnbr); Till(t += 13158); }
}

/* the ADC: every input is at 0 V, read at once; but for the chip's temperature, of which Linux knows this computer's */
void HAL_NVIC_ClearPendingIRQ(IRQn_Type n) { (void)n; }
static uint32_t AdcCh;
#define NONE(t) { (void)h; return t; }
HAL_StatusTypeDef HAL_ADC_Init(ADC_HandleTypeDef *h) NONE(HAL_OK)
HAL_StatusTypeDef HAL_ADC_DeInit(ADC_HandleTypeDef *h) NONE(HAL_OK)
HAL_StatusTypeDef HAL_ADC_ConfigChannel(ADC_HandleTypeDef *h, ADC_ChannelConfTypeDef *c) { (void)h; AdcCh = c->Channel; return HAL_OK; }
HAL_StatusTypeDef HAL_ADC_Start(ADC_HandleTypeDef *h) { h->Instance->ISR |= ADC_ISR_EOC | ADC_ISR_EOS; return HAL_OK; }
HAL_StatusTypeDef HAL_ADC_PollForConversion(ADC_HandleTypeDef *h, uint32_t t) NONE(HAL_OK)
#define CAL30 (*(uint16_t *)0x1FF1E820)         /* what the sensor reads at 30 and at 110 degrees */
#define CAL110 (*(uint16_t *)0x1FF1E840)
uint32_t HAL_ADC_GetValue(const ADC_HandleTypeDef *h) {
    double t;
    h->Instance->ISR &= ~(ADC_ISR_EOC | ADC_ISR_EOS);
    if(AdcCh != ADC_CHANNEL_TEMPSENSOR || !OsTemperature(&t) || CAL110 <= CAL30) return 0;
    return (uint32_t)(CAL30 + (t - 30) * (CAL110 - CAL30) / 80 + 0.5);
}

void WinPinsReset(void) {                       /* as a reset leaves them */
    if(!Pi) return;
    for(unsigned i = 0; i < NW; i++) if(W[i].on || W[i].ran) { OsPwm(GpioOf[W[i].pin], 0, 0); W[i].on = W[i].ran = 0; }
    for(int i = 0; i < 2; i++) { if(B[i].open == 2) OsI2cClose(i); if(S[i].open == 2) OsSpiClose(i); B[i].open = S[i].open = 0; free(B[i].q); B[i].q = NULL; }
    for(int g = 0; g < 28; g++) if(G[g].port) { OsPinSet(g, OSPIN_FREE, 0, 0, 0); G[g].port = NULL; }
    memset(Held, 0, sizeof(Held)); memset(Out, 0, sizeof(Out));
}
#define X(f) void f(void); void Pin_##f(void) { if(Pi) f(); else WinNoHardware(); }
WIN_PIN_WORDS(X)
