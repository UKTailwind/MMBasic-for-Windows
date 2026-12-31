/* ST's chip library, as far as the CMM2's source needs it, over win/os.c. The chip's registers are plain memory at their
   own addresses (os.c), so what only writes a register is left as it is: here are the calls that must do something.
   Those that need do nothing are in stubs.S. */
#include "main.h"
#include "Hardware_Includes.h"
#include "os.h"
#include "hw.h"
extern void WinResetComs(void);
extern void WinResetNet(void);
#undef setmode

uint32_t SystemCoreClock = 480000000;
const uint8_t D1CorePrescTable[16] = {0, 0, 0, 0, 1, 2, 3, 4, 1, 2, 3, 4, 6, 7, 8, 9};
int FirmwareMain(void);
void FatReset(void);
void LayerInputTick(void);                      /* usb.c: keys, mouse, gamepads */

/* ---- time ---- */
static volatile uint32_t Tick; static volatile int TickOn;
HAL_StatusTypeDef HAL_Init(void) { TickOn = 1; return HAL_OK; }        /* (the 1 ms tick starts here on the chip too) */
uint32_t HAL_GetTick(void) { return Tick; }
void HAL_IncTick(void) { Tick++; }
void HAL_Delay(uint32_t ms) { uint64_t end = OsMicros() + ms * 1000ull; while(OsMicros() < end) OsSleepMs(1); }
uint32_t HAL_GetREVID(void) { return 0x2003; }
void uSec(unsigned int us) {                    /* the PC's time given back while there is enough of it */
    uint64_t end = OsMicros() + us, now;
    while((now = OsMicros()) < end) if(end - now > 2500 && !WinPrimask && !WinInISR) OsSleepMs((int)((end - now) / 1000) - 1); else WinPause();
}
uint32_t WinCycles(void) { return (uint32_t)(OsMicros() * 480); }
void WinRelax(void) { if(!WinInISR && !WinPrimask) OsTickWait(); }

/* ---- the timers: each counts at 240 MHz over its prescaler, from when it was started or set. One whose interrupt is on
   has its handler called for each period that has passed ---- */
extern void TIM2_IRQHandler(void), TIM4_IRQHandler(void), TIM5_IRQHandler(void), TIM6_DAC_IRQHandler(void), TIM7_IRQHandler(void),
    TIM8_UP_TIM13_IRQHandler(void), TIM16_IRQHandler(void);
typedef struct { TIM_TypeDef *t; void (*irq)(void); uint8_t wide, on, it; uint64_t start; uint32_t held; } Timer;
static Timer T[] = {
    {TIM1}, {TIM2, TIM2_IRQHandler, 1}, {TIM3}, {TIM4, TIM4_IRQHandler}, {TIM5, TIM5_IRQHandler, 1}, {TIM6, TIM6_DAC_IRQHandler}, {TIM7, TIM7_IRQHandler},
    {TIM8}, {TIM12}, {TIM13, TIM8_UP_TIM13_IRQHandler}, {TIM14}, {TIM15}, {TIM16, TIM16_IRQHandler}, {TIM17},
};
#define NT (sizeof(T) / sizeof(T[0]))
static Timer *Find(void *t) { for(unsigned i = 0; i < NT; i++) if(T[i].t == t) return &T[i]; return NULL; }
int WinTimerIs(void *t) { return Find(t) != NULL; }
static uint64_t Ticks(Timer *t) { return t->on ? (OsMicros() - t->start) * 240 / (t->t->PSC + 1) : t->held; }
uint32_t WinTimerGet(void *timer) {
    Timer *t = Find(timer);
    if(!t) return 0;
    uint64_t n = Ticks(t);
    if(t->it) return (uint32_t)n;               /* (its interrupt moves the start on, so it is never read as having wrapped too soon) */
    return t->wide ? (uint32_t)n : (uint32_t)(t->t->ARR ? n % (t->t->ARR + 1) : n & 0xFFFF);
}
void WinTimerSet(void *timer, uint32_t v) {
    Timer *t = Find(timer);
    if(!t) return;
    t->held = v;
    t->start = OsMicros() - (uint64_t)v * (t->t->PSC + 1) / 240;
}
static void Start(TIM_HandleTypeDef *h, int it) {
    Timer *t = Find(h->Instance);
    if(!t) return;
    if(!t->on) { t->start = OsMicros() - (uint64_t)t->held * (t->t->PSC + 1) / 240; t->on = 1; }
    if(it) { t->it = 1; t->t->DIER |= TIM_DIER_UIE; }
    t->t->CR1 |= TIM_CR1_CEN;
}
static void Stop(TIM_HandleTypeDef *h) {
    Timer *t = Find(h->Instance);
    if(!t) return;
    if(t->on) { t->held = WinTimerGet(t->t); t->on = 0; }
    t->it = 0; t->t->DIER &= ~TIM_DIER_UIE;
    t->t->CR1 &= ~TIM_CR1_CEN;
}
HAL_StatusTypeDef HAL_TIM_Base_Init(TIM_HandleTypeDef *h) {
    h->Instance->PSC = h->Init.Prescaler; h->Instance->ARR = h->Init.Period; h->State = HAL_TIM_STATE_READY;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_TIM_PWM_Init(TIM_HandleTypeDef *h) { return HAL_TIM_Base_Init(h); }
HAL_StatusTypeDef HAL_TIM_Base_Start(TIM_HandleTypeDef *h) { Start(h, 0); return HAL_OK; }
HAL_StatusTypeDef HAL_TIM_Base_Start_IT(TIM_HandleTypeDef *h) { Start(h, 1); return HAL_OK; }
HAL_StatusTypeDef HAL_TIM_Base_Stop(TIM_HandleTypeDef *h) { Stop(h); return HAL_OK; }
HAL_StatusTypeDef HAL_TIM_Base_Stop_IT(TIM_HandleTypeDef *h) { Stop(h); return HAL_OK; }
HAL_StatusTypeDef HAL_TIM_Base_DeInit(TIM_HandleTypeDef *h) { Stop(h); return HAL_OK; }
int WinTimerOn(void *timer, int *it) { Timer *t = Find(timer); *it = t->it; return t->on; }
static void TimersRun(void) {
    uint64_t now = OsMicros();
    for(unsigned i = 0; i < NT; i++) {
        Timer *t = &T[i];
        if(!t->it || !t->irq || t->t == TIM4) continue;       /* (TIM4: the sound's, sound.c) */
        for(int n = 0; t->it && n < 1000; n++) {               /* (the handler can stop it) */
            uint64_t per = ((uint64_t)t->t->ARR + 1) * (t->t->PSC + 1);     /* in 1/240 of a microsecond */
            if((now - t->start) * 240 < per || now < t->start) break;
            t->start += per / 240 ? per / 240 : 1;
            t->irq();
        }
    }
}

/* ---- the flash: options, saved variables, the library, slots, in a file that is mapped at its address (os.c) ---- */
HAL_StatusTypeDef HAL_FLASH_Program(uint32_t type, uint32_t at, uint32_t from) {
    (void)type;
    if(at < 0x08000000 || at > 0x08200000 - 32) return HAL_ERROR;
    memcpy((void *)at, (const void *)from, 32);
    return HAL_OK;
}
HAL_StatusTypeDef HAL_FLASHEx_Erase(FLASH_EraseInitTypeDef *e, uint32_t *err) {
    uint32_t base = e->Banks == FLASH_BANK_2 ? 0x08100000 : 0x08000000;
    if(e->TypeErase == FLASH_TYPEERASE_SECTORS) { if(e->Sector + e->NbSectors <= 8) memset((void *)(base + e->Sector * 0x20000), 0xFF, e->NbSectors * 0x20000); }
    else memset((void *)base, 0xFF, 0x100000);
    if(err) *err = 0xFFFFFFFF;
    return HAL_OK;
}
static volatile int FlashIrq;
extern void FLASH_IRQHandler(void);
HAL_StatusTypeDef HAL_FLASHEx_Erase_IT(FLASH_EraseInitTypeDef *e) { HAL_FLASHEx_Erase(e, NULL); FlashIrq = 1; return HAL_OK; }

/* ---- the clock: the PC's, moved by what the program sets. The CMM2's backup register says whether its RTC holds UTC
   (OPTION TIMEZONE) or local time ---- */
static uint32_t Bkp[32]; static int64_t RtcOff;
static int RtcUTC(void) { return (Bkp[RTC_BKP_DR3] & 1) && Bkp[RTC_BKP_DR3]; }
static int64_t RtcBase(void) { int64_t u = OsTimeUTC(); return RtcUTC() ? u : u + (int64_t)OsZoneOffset(u / 1000000) * 1000000; }
uint32_t HAL_RTCEx_BKUPRead(const RTC_HandleTypeDef *h, uint32_t r) { (void)h; return r < 32 ? Bkp[r] : 0; }
void HAL_RTCEx_BKUPWrite(const RTC_HandleTypeDef *h, uint32_t r, uint32_t v) {
    (void)h;
    if(r >= 32) return;
    int64_t old = RtcBase();
    Bkp[r] = v;
    if(r == RTC_BKP_DR3) RtcOff += old - RtcBase();             /* (what the RTC shows does not change with its mark) */
}
static void Civil(int64_t days, int *y, int *m, int *d) {
    days += 719468;
    int64_t era = (days >= 0 ? days : days - 146096) / 146097; unsigned doe = (unsigned)(days - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    *d = doy - (153 * mp + 2) / 5 + 1; *m = mp < 10 ? mp + 3 : mp - 9; *y = (int)(yoe + era * 400) + (*m <= 2);
}
static int64_t Days(int y, int m, int d) {
    y -= m <= 2;
    int64_t era = (y >= 0 ? y : y - 399) / 400; unsigned yoe = (unsigned)(y - era * 400), doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    return era * 146097 + (int64_t)(yoe * 365 + yoe / 4 - yoe / 100 + doy) - 719468;
}
static int64_t RtcNow(void) { return RtcBase() + RtcOff; }
static uint8_t ToBcd(int v) { return (uint8_t)(v / 10 << 4 | v % 10); }
static int64_t RtcLast;                                         /* (GetDate gives the date of the GetTime before it) */
HAL_StatusTypeDef HAL_RTC_GetTime(const RTC_HandleTypeDef *h, RTC_TimeTypeDef *t, uint32_t f) {
    (void)h;
    RtcLast = RtcNow();
    int s = (int)(RtcLast / 1000000 % 86400);
    memset(t, 0, sizeof(*t));
    t->Hours = s / 3600; t->Minutes = s / 60 % 60; t->Seconds = s % 60;
    if(f == RTC_FORMAT_BCD) { t->Hours = ToBcd(t->Hours); t->Minutes = ToBcd(t->Minutes); t->Seconds = ToBcd(t->Seconds); }
    t->SecondFraction = 4095;
    t->SubSeconds = 4095 - (uint32_t)(RtcLast % 1000000 * 4096 / 1000000);
    return HAL_OK;
}
HAL_StatusTypeDef HAL_RTC_GetDate(const RTC_HandleTypeDef *h, RTC_DateTypeDef *d, uint32_t f) {
    int y, m, dd; int64_t days = (RtcLast ? RtcLast : RtcNow()) / 86400000000LL;
    (void)h;
    Civil(days, &y, &m, &dd);
    d->Year = y % 100; d->Month = m; d->Date = dd; d->WeekDay = (days + 3) % 7 + 1;
    if(f == RTC_FORMAT_BCD) { d->Year = ToBcd(d->Year); d->Month = ToBcd(d->Month); d->Date = ToBcd(d->Date); }
    return HAL_OK;
}
HAL_StatusTypeDef HAL_RTC_SetTime(RTC_HandleTypeDef *h, RTC_TimeTypeDef *t, uint32_t f) {
    int64_t now = RtcNow();
    (void)h; (void)f;
    RtcOff += now / 86400000000LL * 86400000000LL + (t->Hours * 3600LL + t->Minutes * 60 + t->Seconds) * 1000000 - now;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_RTC_SetDate(RTC_HandleTypeDef *h, RTC_DateTypeDef *d, uint32_t f) {
    int64_t now = RtcNow();
    (void)h; (void)f;
    RtcOff += (Days(2000 + d->Year, d->Month, d->Date) - now / 86400000000LL) * 86400000000LL;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_RTCEx_SetSynchroShift(RTC_HandleTypeDef *h, uint32_t add1s, uint32_t sub) {
    (void)h;
    RtcOff += (add1s == RTC_SHIFTADD1S_SET ? 1000000 : 0) - (int64_t)sub * 1000000 / 4096;
    return HAL_OK;
}

/* ---- the console's serial port: its own interrupt handler moves the bytes ---- */
extern void USART1_IRQHandler(void), USART2_IRQHandler(void), UART4_IRQHandler(void);
extern UART_HandleTypeDef huart1, huart2, huart4;
extern volatile int ConsoleRxBufHead, ConsoleRxBufTail;
extern char BreakKey;
void OsConsoleFlush(void);
int OsConsoleHas(int c);                        /* c is waiting: what comes before it is dropped */
int WinTyped;                                   /* a character has come from the keyboard or the console since the last crash */
static void ConsoleRun(void) {
    UART_HandleTypeDef *u = Option.ConsolePort == 1 ? &huart2 : Option.ConsolePort == 2 ? &huart4 : &huart1;
    void (*irq)(void) = Option.ConsolePort == 1 ? USART2_IRQHandler : Option.ConsolePort == 2 ? UART4_IRQHandler : USART1_IRQHandler;
    if(!u->Instance) return;
    if(u->Instance->CR1 & (USART_CR1_RXNEIE_RXFNEIE)) for(;;) {
        int used = (ConsoleRxBufHead - ConsoleRxBufTail + CONSOLE_RX_BUF_SIZE) % CONSOLE_RX_BUF_SIZE, c;
        if(used > CONSOLE_RX_BUF_SIZE - 40 && !(BreakKey && OsConsoleHas(BreakKey))) break;    /* the rest waits outside; a Ctrl-C does not */
        if((c = OsConsoleGet()) < 0) break;
        WinTyped = 1;
        u->Instance->RDR = c;
        u->Instance->ISR = USART_ISR_RXNE_RXFNE;
        irq();
        u->Instance->ISR = 0;
    }
    int sent = 0;
    while(u->Instance->CR1 & USART_CR1_TCIE) {
        u->Instance->ISR = USART_ISR_TC;
        irq();
        if(!(u->Instance->CR1 & USART_CR1_TCIE)) break;
        OsConsolePut((uint8_t)u->Instance->TDR); sent = 1;
    }
    u->Instance->ISR = USART_ISR_TC | USART_ISR_TXE_TXFNF;
    if(sent) OsConsoleFlush();
}

/* ---- the display controller: its set-up is kept for the window (display.c), and its frame event comes at the rate the
   mode has on a monitor ---- */
extern LTDC_HandleTypeDef hltdc;
volatile uint32_t LayerClut[2][256]; volatile int LayerShown[2], LayerChanged;
static uint64_t FrameAt; static int FrameOn;
double LayerFrameUs = 1e6 / 60; static double PixelHz = 49.5e6;
HAL_StatusTypeDef HAL_LTDC_Init(LTDC_HandleTypeDef *h) {
    WinHwMode(h);
    LayerFrameUs = (h->Init.TotalWidth + 1.0) * (h->Init.TotalHeigh + 1.0) * 1e6 / PixelHz;
    if(LayerFrameUs < 5000 || LayerFrameUs > 50000) LayerFrameUs = 1e6 / 60;
    LayerShown[0] = LayerShown[1] = 0;
    h->State = HAL_LTDC_STATE_READY;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_LTDC_DeInit(LTDC_HandleTypeDef *h) { (void)h; LTDC->GCR &= ~LTDC_GCR_LTDCEN; FrameOn = 0; LayerShown[0] = LayerShown[1] = 0; LayerChanged++; return HAL_OK; }
HAL_StatusTypeDef HAL_LTDC_ConfigLayer(LTDC_HandleTypeDef *h, LTDC_LayerCfgTypeDef *c, uint32_t n) {
    h->LayerCfg[n] = *c;
    WinHwLayer(h, c, n);
    LayerShown[n] = c->ImageWidth && c->ImageHeight;
    LayerChanged++;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_LTDC_SetAddress(LTDC_HandleTypeDef *h, uint32_t a, uint32_t n) {
    h->LayerCfg[n].FBStartAdress = a;
    WinHwAddress(a, n);
    return HAL_OK;
}
HAL_StatusTypeDef HAL_LTDC_ConfigCLUT(LTDC_HandleTypeDef *h, const uint32_t *c, uint32_t size, uint32_t n) {
    (void)h;
    for(uint32_t i = 0; i < size && i < 256; i++) LayerClut[n][i] = c[i];
    return HAL_OK;
}
void WinClut(int n, uint32_t rgb) { LayerClut[0][n & 255] = rgb & 0xFFFFFF; }
HAL_StatusTypeDef HAL_LTDC_ProgramLineEvent(LTDC_HandleTypeDef *h, uint32_t line) { (void)h; WinHwLineEvent(line); if(!FrameOn) FrameAt = OsMicros(); FrameOn = 1; return HAL_OK; }
extern void HAL_LTDC_LineEventCallback(LTDC_HandleTypeDef *h);
void LayerFrame(void);                          /* display.c: the picture handed to the window */
extern void CEC_IRQHandler(void), PendSV_Handler(void);
static void FramesRun(void) {
    uint64_t now = OsMicros();
    WinHwSettle();
    static double part;                         /* (the rate exactly, over many frames) */
    if(!FrameOn || now - FrameAt < (uint64_t)(LayerFrameUs + part)) return;
    double due = LayerFrameUs + part;
    FrameAt += (uint64_t)due; part = due - (uint64_t)due;
    if(now - FrameAt > 200000) FrameAt = now;
    LayerFrame();
    HAL_LTDC_LineEventCallback(&hltdc);
}
HAL_StatusTypeDef PLL3_Config(RCC_PLL3InitTypeDef *p, uint32_t d) { (void)d; PixelHz = 8e6 / p->PLL3M * (p->PLL3N + p->PLL3FRACN / 8192.0) / p->PLL3R; WinHwPll3(p); return HAL_OK; }
uint32_t WinScanline(void) {                    /* the line on its way to the monitor (LTDC->CPSR) */
    return WinHwLine((OsMicros() - FrameAt) / LayerFrameUs);
}

/* what the source asks for with a software interrupt: NVIC_SetPendingIRQ, and PendSV */
static void PendingRun(void) {
    if(NVIC->ISPR[CEC_IRQn >> 5] & 1u << (CEC_IRQn & 31)) { NVIC->ISPR[CEC_IRQn >> 5] &= ~(1u << (CEC_IRQn & 31)); CEC_IRQHandler(); }
    if((SCB->ICSR & SCB_ICSR_PENDSVSET_Msk) && !WinBasepri) { SCB->ICSR &= ~SCB_ICSR_PENDSVSET_Msk; PendSV_Handler(); }
}

/* ---- pins: there are none. An input reads as pulled up, an output as what was written ---- */
GPIO_PinState HAL_GPIO_ReadPin(const GPIO_TypeDef *p, uint16_t pin) { return p->IDR & pin ? GPIO_PIN_SET : GPIO_PIN_RESET; }
void HAL_GPIO_WritePin(GPIO_TypeDef *p, uint16_t pin, GPIO_PinState s) { if(s) p->ODR |= pin, p->IDR |= pin; else p->ODR &= ~pin, p->IDR &= ~pin; }

/* the buses have nothing on them */
#define NONE(t) { (void)h; return t; }
void WinPins(void *port, uint32_t v) {          /* a write to BSRR: these high, those low */
    GPIO_TypeDef *p = port;
    p->ODR = (p->ODR & ~(v >> 16)) | (v & 0xFFFF); p->IDR = (p->IDR & ~(v >> 16)) | (v & 0xFFFF);
}
void HAL_GPIO_Init(GPIO_TypeDef *p, const GPIO_InitTypeDef *g) {
    if((g->Mode & 3) == 1) p->IDR = (p->IDR & ~g->Pin) | (p->ODR & g->Pin);
    else if(g->Pull == GPIO_PULLDOWN) p->IDR &= ~g->Pin; else p->IDR |= g->Pin;
    GPIOF->IDR &= ~(1u << 9);                   /* wired to ground, as a G2's and a G3's */
}
int WinNoDevice(uint32_t timeout) { (void)timeout; return 1; }  /* I2C: nothing answers */

/* the ADC: every input is at 0 V, read at once */
void HAL_NVIC_ClearPendingIRQ(IRQn_Type n) { (void)n; }
HAL_StatusTypeDef HAL_ADC_Init(ADC_HandleTypeDef *h) NONE(HAL_OK)
HAL_StatusTypeDef HAL_ADC_DeInit(ADC_HandleTypeDef *h) NONE(HAL_OK)
HAL_StatusTypeDef HAL_ADC_ConfigChannel(ADC_HandleTypeDef *h, ADC_ChannelConfTypeDef *c) NONE(HAL_OK)
HAL_StatusTypeDef HAL_ADC_Start(ADC_HandleTypeDef *h) { h->Instance->ISR |= ADC_ISR_EOC | ADC_ISR_EOS; return HAL_OK; }
HAL_StatusTypeDef HAL_ADC_PollForConversion(ADC_HandleTypeDef *h, uint32_t t) NONE(HAL_OK)
uint32_t HAL_ADC_GetValue(const ADC_HandleTypeDef *h) { h->Instance->ISR &= ~(ADC_ISR_EOC | ADC_ISR_EOS); return 0; }

HAL_StatusTypeDef HAL_I2C_Master_Transmit(I2C_HandleTypeDef *h, uint16_t a, uint8_t *d, uint16_t n, uint32_t t) NONE(HAL_ERROR)
HAL_StatusTypeDef HAL_I2C_Master_Receive(I2C_HandleTypeDef *h, uint16_t a, uint8_t *d, uint16_t n, uint32_t t) NONE(HAL_ERROR)
HAL_StatusTypeDef HAL_I2C_IsDeviceReady(I2C_HandleTypeDef *h, uint16_t a, uint32_t n, uint32_t t) NONE(HAL_ERROR)
HAL_StatusTypeDef HAL_I2C_Master_Transmit_IT(I2C_HandleTypeDef *h, uint16_t a, uint8_t *d, uint16_t n) NONE(HAL_ERROR)
HAL_StatusTypeDef HAL_I2C_Master_Receive_IT(I2C_HandleTypeDef *h, uint16_t a, uint8_t *d, uint16_t n) NONE(HAL_ERROR)
HAL_I2C_StateTypeDef HAL_I2C_GetState(const I2C_HandleTypeDef *h) NONE(HAL_I2C_STATE_READY)
HAL_StatusTypeDef HAL_SPI_TransmitReceive(SPI_HandleTypeDef *h, const uint8_t *t, uint8_t *r, uint16_t n, uint32_t to) { (void)h; memset(r, 0xFF, n); return HAL_OK; }
HAL_StatusTypeDef HAL_RNG_GenerateRandomNumber(RNG_HandleTypeDef *h, uint32_t *v) { (void)h; OsRandom(v, 4); return HAL_OK; }
uint32_t HAL_RCC_GetPCLK2Freq(void) { return 120000000; }
uint32_t HAL_RCCEx_GetPeriphCLKFreq(uint64_t p) { (void)p; return 200000000; }
void __set_MSP(uint32_t v) { (void)v; }

/* the UARTs: Init as the library's leaves the registers the source looks at (sound and serial ports: later) */
HAL_StatusTypeDef HAL_UART_Init(UART_HandleTypeDef *u) {
    u->gState = u->RxState = HAL_UART_STATE_READY;
    u->Instance->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE;
    u->Instance->ISR = USART_ISR_TC | USART_ISR_TXE_TXFNF;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_RS485Ex_Init(UART_HandleTypeDef *u, uint32_t p, uint32_t a, uint32_t d) { (void)p; (void)a; (void)d; return HAL_UART_Init(u); }
HAL_StatusTypeDef HAL_UART_DeInit(UART_HandleTypeDef *u) { u->Instance->CR1 = 0; return HAL_OK; }
HAL_StatusTypeDef HAL_UART_Receive_IT(UART_HandleTypeDef *u, uint8_t *d, uint16_t n) { (void)d; (void)n; u->Instance->CR1 |= USART_CR1_RXNEIE_RXFNEIE; return HAL_OK; }

/* ---- stacks (Thread.c, Draw.c) ---- */
int WinStackSize(int asked) { return (0x10000 + asked * 4 + 0xFFFF) & ~0xFFFF; }
char *WinStackAlloc(int size) { return OsAlloc(size); }
void WinStackFree(char *s) { OsFree(s); }
uint32_t *WinStackMake(char *stack, int size, void (*fn)(void)) {      /* as ThreadSwap leaves one: win/cpu.S, lin/cpu_*.S */
    uint64_t *r = (uint64_t *)((((uintptr_t)stack + size) & ~63ull) - 64);
#if defined(__linux__) && defined(__x86_64__)   /* the limit, 6 registers, where to go on */
    memset(r - 7, 0, 72);
    r[-7] = (uintptr_t)stack; r[0] = (uint64_t)(uintptr_t)fn;
    return (uint32_t *)(r - 7);
#elif defined(__linux__)                        /* the limit, 8 floating-point registers, x19 to x30 */
    r -= 22;
    memset(r, 0, 176);
    r[0] = (uintptr_t)stack; r[21] = (uint64_t)(uintptr_t)fn;
    return (uint32_t *)r;
#endif
    *r = (uint64_t)(uintptr_t)fn;
    uint64_t *g = r - 11;                       /* 8 registers above: 3 limits */
    memset(g, 0, 88);
    g[0] = g[1] = (uintptr_t)stack; g[2] = (uintptr_t)stack + size;    /* DeallocationStack, StackLimit, StackBase */
    memset((char *)g - 160, 0, 160);
    return (uint32_t *)((char *)g - 160);
}
void *WinFloodStack(void) { static char *s; if(!s) s = OsAlloc(0x4000000); return s + 0x4000000 - 64; }

/* the assembler's (assember.S) */
uint64_t *clearpage(void *p) { return memset(p, 0, 256), (uint64_t *)p + 32; }
void clearvar(void *p) { memset(p, 0, 60); }

/* ---- the start, the tick and the reset ---- */
extern void SysTick_Handler(void);
void SoundTick(void);
void SoundReset(void);
void WinTick(int ms) {
    if(!TickOn) return;
    while(ms-- > 0) SysTick_Handler();
    TimersRun();
    SoundTick();
    if(FlashIrq) { FlashIrq = 0; FLASH_IRQHandler(); }
    FramesRun();
    PendingRun();
    LayerInputTick();
    ConsoleRun();
    { extern void WinCSubTick(void); WinCSubTick(); }
}
void WinCrashLoop(void);
void WinResetWhy(void) { extern volatile int ConsoleTxBufHead, ConsoleTxBufTail; ConsoleTxBufTail = ConsoleTxBufHead; _excep_code = Option.Autorun ? RESTART_NOAUTORUN : 0; }     /* the reset key: as the CMM2's button, but to the prompt with OPTION AUTORUN too */
void WinCrash(uint32_t pc, uint32_t lr, uint32_t addr) {
    static uint64_t when[3]; static int k;          /* (three in ten seconds with nothing typed: it cannot start) */
    uint64_t now = OsMicros();
    if(WinTyped) when[0] = when[1] = when[2] = 0;
    WinTyped = 0;
    if(when[k] && now - when[k] < 10000000) WinCrashLoop();
    when[k] = now; k = (k + 1) % 3;
    extern void CrashRestart(uint32_t *frame);
    uint32_t *f = (uint32_t *)0x24000000;       /* what the ARM would have pushed */
    f[5] = lr; f[6] = pc;
    SCB->CFSR = addr != 0xFFFFFFFFu ? SCB_CFSR_BFARVALID_Msk | SCB_CFSR_PRECISERR_Msk : SCB_CFSR_UNDEFINSTR_Msk;
    SCB->BFAR = addr;
    CrashRestart(f);
}
void WinCrashLoop(void) { OsFatal("MMBasic failed three times as it started. The file flash.bin in %LOCALAPPDATA%\\MMBasic holds its options: move it away to start afresh."); }
void WinFirstStart(void) {                      /* the keyboard's country, from Windows (usb.c uses Windows' own letters all the same) */
    static const struct { int lang, kb; } k[] = {{0x0409, CONFIG_US}, {0x07, CONFIG_DE}, {0x0C, CONFIG_FR}, {0x10, CONFIG_IT}, {0x0A, CONFIG_ES}, {0x0813, CONFIG_BE}, {0x080C, CONFIG_BE}};
    int l = OsKeyboardLanguage(), n = CONFIG_UK;
    for(unsigned i = 0; i < sizeof(k) / sizeof(k[0]); i++) if(l == k[i].lang || (l & 0x3FF) == k[i].lang) n = k[i].kb;
    Option.USBKeyboard = n;
    SaveOptions(0);
    _excep_code = 0;
    { extern volatile int ConsoleTxBufHead, ConsoleTxBufTail; ConsoleTxBufTail = ConsoleTxBufHead; }      /* (the banner comes again) */
    SoftReset();                                /* (what the start has set up so far read the options blank) */
}
void WinMain2(void) { WinLimitsSet(); WinPrimask = 0; FirmwareMain(); }
void WinResetState(void) {
    for(unsigned i = 0; i < NT; i++) { T[i].on = T[i].it = 0; T[i].held = 0; }
    FrameOn = FlashIrq = TickOn = 0; Tick = 0;
    LayerShown[0] = LayerShown[1] = 0;
    SoundReset();
    FatReset();
    { extern void WinCmdReset(void); WinCmdReset(); }
    WinResetComs();
    WinResetNet();
    { void WinAppReset(void); WinAppReset(); }
    { void WinCSubReset(void); WinCSubReset(); }
}
void WinRegisters(void) {                       /* after the memory has been cleared: what the start-up waits for or looks at */
    static GPIO_TypeDef *const ports[] = {GPIOA, GPIOB, GPIOC, GPIOD, GPIOE, GPIOF, GPIOG, GPIOH, GPIOI, GPIOJ, GPIOK};
    static int first = 1;
    for(unsigned i = 0; i < sizeof(ports) / sizeof(ports[0]); i++) ports[i]->IDR = 0xFFFF;
    GPIOF->IDR = 0xFFFF & ~(1u << 9);           /* (getVersion: a G2 or a G3) */
    SCB->VTOR = 0x08000000;                     /* (a CSUB finds its table by it: csub.c) */
    *(uint32_t *)&SCB->CPUID = 0x411FC271;          /* a Cortex-M7 */
    PWR->D3CR = PWR_D3CR_VOSRDY; PWR->CSR1 = PWR_CSR1_ACTVOSRDY;
    RCC->CR = RCC_CR_HSIRDY | RCC_CR_HSERDY | RCC_CR_PLL1RDY | RCC_CR_PLL2RDY;
    RCC->RSR = first ? RCC_RSR_PORRSTF : RCC_RSR_SFTRSTF;
    RCC->PLLCFGR = RCC_PLLCFGR_DIVQ1EN;         /* (HdmiAudioStart: PLL1's Q runs) */
    first = 0;
}
