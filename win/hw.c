/* hw.c: the chip's registers, for a loadable program that uses them itself. Their addresses are ordinary memory here (os.c's Map), so what a program writes stays there
   and nothing happens. tools/sdk/arm.py makes each place in a program that reaches a register call WinHw() with the address just before: a service that only MMBasic for
   Windows has (cmm2win.h). It does what the last writes ask for, then brings up to date the registers that the chip itself changes.
     display controller   the line now shown, the timing, layer 1's window, address, pitch and lines, the border's colour: the window shows what a monitor would
     DMA2D                every mode and colour format but YCbCr; a copy is finished as soon as it is asked for
     RCC                  a clock is ready as soon as it is on; PLL3, the pixel clock, gives the frame rate
     DWT, SysTick, timers, RNG, GPIO    the counters count; random numbers; an output reads as it was set
     MPU, cache, AXI      nothing to do: what is written stays
   The firmware's own calls of the HAL put their settings here too (hal.c), so a program reads what it would find on a Colour Maximite. */
#include "main.h"
#include "ltdc.h"
#include "os.h"
#include "hw.h"
extern volatile uint32_t LayerClut[2][256]; extern volatile int LayerShown[2], LayerChanged; extern double LayerFrameUs;
uint32_t WinTimerGet(void *timer); void WinPins(void *port, uint32_t v);
static LTDC_Layer_TypeDef *Layer(int n) { return n ? LTDC_Layer2 : LTDC_Layer1; }

/* ---- the display controller: what the firmware set last, to know when a program has changed it ---- */
#define NREG 12
static volatile uint32_t *const Reg[NREG] = {&LTDC->SSCR, &LTDC->BPCR, &LTDC->AWCR, &LTDC->TWCR, &LTDC->BCCR, &LTDC_Layer1->WHPCR, &LTDC_Layer1->WVPCR, &LTDC_Layer1->PFCR, &LTDC_Layer1->CFBAR, &LTDC_Layer1->CFBLR, &LTDC_Layer1->CFBLNR, &RCC->PLL3DIVR};
static uint32_t Set[NREG], Twcr, Divr, FrameLine;
static void Noted(void) { for(int i = 0; i < NREG; i++) Set[i] = *Reg[i]; Twcr = LTDC->TWCR; Divr = RCC->PLL3DIVR; }
static int Each(uint32_t format) { return format == LTDC_PIXEL_FORMAT_ARGB8888 ? 4 : format == LTDC_PIXEL_FORMAT_RGB888 ? 3 : format == LTDC_PIXEL_FORMAT_L8 || format == LTDC_PIXEL_FORMAT_AL44 ? 1 : 2; }
void WinHwPll3(RCC_PLL3InitTypeDef *p) {
    RCC->PLLCKSELR = (RCC->PLLCKSELR & ~RCC_PLLCKSELR_DIVM3) | p->PLL3M << RCC_PLLCKSELR_DIVM3_Pos;
    RCC->PLL3DIVR = (p->PLL3N - 1) | (p->PLL3P - 1) << 9 | (p->PLL3Q - 1) << 16 | (p->PLL3R - 1) << 24; RCC->PLL3FRACR = p->PLL3FRACN << 3;
    RCC->CR |= RCC_CR_PLL3ON | RCC_CR_PLL3RDY;
    Noted();
}
static void Rate(void) {                        /* the frame's time, from the registers */
    uint32_t m = (RCC->PLLCKSELR & RCC_PLLCKSELR_DIVM3) >> RCC_PLLCKSELR_DIVM3_Pos, d = RCC->PLL3DIVR;
    double hz = 8e6 / (m ? m : 1) * ((d & 0x1FF) + 1 + (RCC->PLL3FRACR >> 3) / 8192.0) / ((d >> 24 & 0x7F) + 1), us = ((LTDC->TWCR >> 16 & 0xFFF) + 1.0) * ((LTDC->TWCR & 0x7FF) + 1.0) * 1e6 / hz;
    if(us >= 5000 && us <= 50000) LayerFrameUs = us;
}
void WinHwMode(LTDC_HandleTypeDef *h) {
    LTDC_InitTypeDef *i = &h->Init;
    LTDC->SSCR = i->HorizontalSync << 16 | i->VerticalSync; LTDC->BPCR = i->AccumulatedHBP << 16 | i->AccumulatedVBP;
    LTDC->AWCR = i->AccumulatedActiveW << 16 | i->AccumulatedActiveH; LTDC->TWCR = i->TotalWidth << 16 | i->TotalHeigh;
    LTDC->GCR = (LTDC->GCR & ~0xF0000000u) | i->HSPolarity | i->VSPolarity | i->DEPolarity | i->PCPolarity | LTDC_GCR_LTDCEN;
    LTDC->BCCR = i->Backcolor.Red << 16 | i->Backcolor.Green << 8 | i->Backcolor.Blue;
    Noted();
}
void WinHwLayer(LTDC_HandleTypeDef *h, LTDC_LayerCfgTypeDef *c, int n) {
    LTDC_Layer_TypeDef *l = Layer(n); int e = Each(c->PixelFormat);
    l->WHPCR = (c->WindowX1 + h->Init.AccumulatedHBP) << 16 | (c->WindowX0 + h->Init.AccumulatedHBP + 1);
    l->WVPCR = (c->WindowY1 + h->Init.AccumulatedVBP) << 16 | (c->WindowY0 + h->Init.AccumulatedVBP + 1);
    l->PFCR = c->PixelFormat; l->CACR = c->Alpha; l->BFCR = c->BlendingFactor1 | c->BlendingFactor2; l->DCCR = c->Backcolor.Red << 16 | c->Backcolor.Green << 8 | c->Backcolor.Blue | c->Alpha0 << 24;
    l->CFBAR = c->FBStartAdress; l->CFBLR = (c->ImageWidth * e) << 16 | ((c->WindowX1 - c->WindowX0) * e + 7); l->CFBLNR = c->ImageHeight; l->CR |= LTDC_LxCR_LEN;
    Noted();
}
void WinHwAddress(uint32_t a, int n) { Layer(n)->CFBAR = a; if(!n) Set[8] = a; }
void WinHwLineEvent(uint32_t line) { LTDC->LIPCR = FrameLine = line; }
uint32_t WinHwLine(double part) {               /* the line on its way to the monitor, part of a frame after the frame's event */
    uint32_t all = (LTDC->TWCR & 0x7FF) + 1;
    return all > 1 ? (FrameLine + (uint32_t)(part * all)) % all : 0;
}
int WinHwChanged(void) { for(int i = 1; i < NREG - 1; i++) if(i != 3 && i != 8 && *Reg[i] != Set[i]) return 1; return 0; }     /* (an address alone, 8: the picture is as it was) */
static int Timed(void) { return LTDC->BPCR != Set[1] || LTDC->AWCR != Set[2]; }
void WinHwDone(void) {                          /* a program has ended: what it left changed, as the firmware had it */
    int k = 0;
    for(int i = 0; i < NREG; i++) if(*Reg[i] != Set[i]) { *Reg[i] = Set[i]; k = 1; }
    if(k) { Rate(); LayerChanged++; }
    Twcr = LTDC->TWCR; Divr = RCC->PLL3DIVR;
    DMA2D->CR = DMA2D->ISR = 0;
}
/* the picture as the registers have it: the layer's window in the active area, the border round it. 0: there is none */
int WinHwPicture(OsFrame *f, uint32_t *bytes, int *hs) {
    LTDC_Layer_TypeDef *l = LTDC_Layer1; uint32_t x = LTDC->BPCR >> 16 & 0xFFF, y = LTDC->BPCR & 0x7FF;
    int w = (LTDC->AWCR >> 16 & 0xFFF) - x, h = (LTDC->AWCR & 0x7FF) - y;
    if(Timed()) *hs = w * 10 < h * 9 ? 2 : 1;   /* (the program's own timing: pixels as wide as a monitor shows them) */
    if(w < 16 || h < 16 || w > 2048 || h > 2048) return 0;
    f->w = w; f->h = h; f->kind = l->PFCR == LTDC_PIXEL_FORMAT_RGB565 ? OSK_565 : OSK_8888;
    *bytes = w * h * (f->kind == OSK_565 ? 2 : 4);
    return 1;
}
void WinHwFill(OsFrame *f) {
    LTDC_Layer_TypeDef *l = LTDC_Layer1; int e = Each(l->PFCR), n = f->w * f->h, i, j; uint32_t back = LTDC->BCCR & 0xFFFFFF;
    int x0 = (int)(l->WHPCR & 0xFFF) - (int)(LTDC->BPCR >> 16 & 0xFFF) - 1, x1 = (int)(l->WHPCR >> 16 & 0xFFF) - (int)(LTDC->BPCR >> 16 & 0xFFF);       /* from x0 to before x1 */
    int y0 = (int)(l->WVPCR & 0x7FF) - (int)(LTDC->BPCR & 0x7FF) - 1, y1 = (int)(l->WVPCR >> 16 & 0x7FF) - (int)(LTDC->BPCR & 0x7FF);
    int pitch = l->CFBLR >> 16 & 0x1FFF, wide = ((int)(l->CFBLR & 0x1FFF) - 7) / e, lines = l->CFBLNR & 0x7FF; const uint8_t *from = (const uint8_t *)(uintptr_t)l->CFBAR;
    if(f->kind == OSK_565) { uint16_t c = (back >> 8 & 0xF800) | (back >> 5 & 0x7E0) | (back >> 3 & 0x1F), *o = (uint16_t *)f->raw; for(i = 0; i < n; i++) o[i] = c; }
    else { uint32_t *o = (uint32_t *)f->raw; for(i = 0; i < n; i++) o[i] = back; }
    if(!(l->CR & LTDC_LxCR_LEN) || !LayerShown[0]) return;
    if(x1 - x0 < wide) wide = x1 - x0;
    if(y1 - y0 < lines) lines = y1 - y0;
    for(j = 0; j < lines; j++, from += pitch) {
        int y = y0 + j, a = x0 < 0 ? -x0 : 0, b = x0 + wide > f->w ? f->w - x0 : wide;
        if(y < 0 || y >= f->h || a >= b) continue;
        if(f->kind == OSK_565) { memcpy(f->raw + ((size_t)y * f->w + x0 + a) * 2, from + a * 2, (b - a) * 2); continue; }
        uint32_t *o = (uint32_t *)f->raw + (size_t)y * f->w + x0;
        if(e == 4) memcpy(o + a, from + a * 4, (b - a) * 4);
        else if(e == 1) for(i = a; i < b; i++) o[i] = LayerClut[0][from[i]] & 0xFFFFFF;
        else if(e == 3) for(i = a; i < b; i++) o[i] = from[i * 3] | from[i * 3 + 1] << 8 | from[i * 3 + 2] << 16;
        else for(i = a; i < b; i++) { uint16_t v = ((const uint16_t *)from)[i]; o[i] = l->PFCR == LTDC_PIXEL_FORMAT_ARGB4444 ? (v & 0xF00) * 0x1100 | (v & 0xF0) * 0x110 | (v & 15) * 0x11 : (v & 0x7C00) << 9 | (v & 0x3E0) << 6 | (v & 0x1F) << 3; }
    }
}

/* ---- the DMA2D ---- */
static uint32_t In(const uint8_t *p, int i, uint32_t cr, uint32_t colour, const volatile uint32_t *clut) {       /* one pixel as ARGB8888 */
    uint32_t v, c;
    switch(cr & 15) {
    case 0: c = ((const uint32_t *)p)[i]; break;
    case 1: p += i * 3; c = 0xFF000000 | p[2] << 16 | p[1] << 8 | p[0]; break;
    case 2: v = ((const uint16_t *)p)[i]; c = 0xFF000000 | (v & 0xF800) << 8 | (v & 0xE000) << 3 | (v & 0x7E0) << 5 | (v & 0x600) >> 1 | (v & 0x1F) << 3 | (v & 0x1C) >> 2; break;
    case 3: v = ((const uint16_t *)p)[i]; c = (v & 0x8000 ? 0xFF000000 : 0) | (v & 0x7C00) << 9 | (v & 0x7000) << 4 | (v & 0x3E0) << 6 | (v & 0x380) << 1 | (v & 0x1F) << 3 | (v & 0x1C) >> 2; break;
    case 4: v = ((const uint16_t *)p)[i]; c = (v >> 12) * 0x11000000u | (v & 0xF00) * 0x1100 | (v & 0xF0) * 0x110 | (v & 15) * 0x11; break;
    case 5: c = clut[p[i]]; break;
    case 6: c = (clut[p[i] & 15] & 0xFFFFFF) | (p[i] >> 4) * 0x11000000u; break;
    case 7: c = (clut[p[i * 2]] & 0xFFFFFF) | (uint32_t)p[i * 2 + 1] << 24; break;
    case 8: c = clut[p[i >> 1] >> (i & 1) * 4 & 15]; break;
    case 9: c = (colour & 0xFFFFFF) | (uint32_t)p[i] << 24; break;
    case 10: c = (colour & 0xFFFFFF) | (p[i >> 1] >> (i & 1) * 4 & 15) * 0x11000000u; break;
    default: c = 0;
    }
    uint32_t a = c >> 24;
    if(cr & DMA2D_FGPFCCR_AI) a = 255 - a;
    if((cr >> 16 & 3) == 1) a = cr >> 24; else if((cr >> 16 & 3) == 2) a = a * (cr >> 24) / 255;
    c = (c & 0xFFFFFF) | a << 24;
    return cr & DMA2D_FGPFCCR_RBS ? (c & 0xFF00FF00) | (c >> 16 & 255) | (c & 255) << 16 : c;
}
static void Out(uint8_t *p, int i, uint32_t f, uint32_t c) {
    if(f & DMA2D_OPFCCR_AI) c ^= 0xFF000000;
    if(f & DMA2D_OPFCCR_RBS) c = (c & 0xFF00FF00) | (c >> 16 & 255) | (c & 255) << 16;
    switch(f & 7) {
    case 0: ((uint32_t *)p)[i] = c; break;
    case 1: p += i * 3; p[0] = c; p[1] = c >> 8; p[2] = c >> 16; break;
    case 2: ((uint16_t *)p)[i] = (c >> 8 & 0xF800) | (c >> 5 & 0x7E0) | (c >> 3 & 0x1F); break;
    case 3: ((uint16_t *)p)[i] = (c >> 16 & 0x8000) | (c >> 9 & 0x7C00) | (c >> 6 & 0x3E0) | (c >> 3 & 0x1F); break;
    case 4: ((uint16_t *)p)[i] = (c >> 16 & 0xF000) | (c >> 12 & 0xF00) | (c >> 8 & 0xF0) | (c >> 4 & 15); break;
    }
}
static const uint8_t InBits[16] = {32, 24, 16, 16, 16, 8, 8, 16, 4, 8, 4, 0, 0, 0, 0, 0}, OutBytes[8] = {4, 3, 2, 2, 2, 0, 0, 0};
static void Table(volatile uint32_t *pf, uint32_t from, volatile uint32_t *to) {        /* a colour table asked for */
    if(!(*pf & DMA2D_FGPFCCR_START)) return;
    const uint8_t *p = (const uint8_t *)(uintptr_t)from; int n = (*pf >> 8 & 255) + 1;
    for(int i = 0; i < n; i++) to[i] = *pf & DMA2D_FGPFCCR_CCM ? 0xFF000000 | p[i * 3 + 2] << 16 | p[i * 3 + 1] << 8 | p[i * 3] : ((const uint32_t *)p)[i];
    *pf &= ~DMA2D_FGPFCCR_START; DMA2D->ISR |= DMA2D_ISR_CTCIF;
}
static void Dma2d(void) {
    DMA2D_TypeDef *d = DMA2D;
    if(d->IFCR) { d->ISR &= ~d->IFCR; d->IFCR = 0; }
    Table(&d->FGPFCCR, d->FGCMAR, d->FGCLUT); Table(&d->BGPFCCR, d->BGCMAR, d->BGCLUT);
    if(d->CR & DMA2D_CR_ABORT) { d->CR &= ~(DMA2D_CR_ABORT | DMA2D_CR_START); return; }
    if(!(d->CR & DMA2D_CR_START)) return;
    d->CR &= ~DMA2D_CR_START;
    int mode = d->CR >> 16 & 7, w = d->NLR >> 16 & 0x3FFF, h = d->NLR & 0xFFFF, x, y, by = d->CR & DMA2D_CR_LOM; uint32_t ff = d->FGPFCCR, bf = d->BGPFCCR, of = d->OPFCCR;
    int o = mode ? OutBytes[of & 7] : InBits[ff & 15] / 8;
    const uint8_t *f = (const uint8_t *)(uintptr_t)d->FGMAR, *b = (const uint8_t *)(uintptr_t)d->BGMAR; uint8_t *t = (uint8_t *)(uintptr_t)d->OMAR;
#define STEP(bits, off) (by ? w * (bits) / 8 + (int)(off) : (w + (int)(off)) * (bits) / 8)
    int fs = STEP(InBits[ff & 15], d->FGOR), bs = STEP(InBits[bf & 15], d->BGOR), ts = STEP(o * 8, d->OOR);
    if(o) for(y = 0; y < h; y++, f += fs, b += bs, t += ts) {
        if(mode == 0) { memmove(t, f, w * o); continue; }
        if(mode == 3) { uint32_t c = d->OCOLR; for(x = 0; x < w; x++) if(o == 4) ((uint32_t *)t)[x] = c; else if(o == 2) ((uint16_t *)t)[x] = c; else { t[x * 3] = c; t[x * 3 + 1] = c >> 8; t[x * 3 + 2] = c >> 16; } continue; }
        for(x = 0; x < w; x++) {
            uint32_t c = mode == 4 ? (d->FGCOLR & 0xFFFFFF) | (ff & 0xFF000000) : In(f, x, ff, d->FGCOLR, d->FGCLUT);
            if(mode != 1) {
                uint32_t g = mode == 5 ? (d->BGCOLR & 0xFFFFFF) | (bf & 0xFF000000) : In(b, x, bf, d->BGCOLR, d->BGCLUT), af = c >> 24, ab = g >> 24, m = af * ab / 255, ao = af + ab - m, r = 0;
                if(ao) for(int s = 0; s < 24; s += 8) r |= (((c >> s & 255) * af + (g >> s & 255) * (ab - m)) / ao & 255) << s;
                c = r | ao << 24;
            }
            Out(t, x, of, c);
        }
    }
    d->ISR |= DMA2D_ISR_TCIF;
}

/* ---- the rest ---- */
static uint32_t Cyc, CycAt, CycOff;
void WinHwSettle(void) {                        /* what has been written and not yet done (at each frame too) */
    if(DMA2D->CR & DMA2D_CR_START || (DMA2D->FGPFCCR | DMA2D->BGPFCCR) & DMA2D_FGPFCCR_START || DMA2D->IFCR) Dma2d();
    if(LTDC->TWCR != Twcr || RCC->PLL3DIVR != Divr) { Twcr = LTDC->TWCR; Divr = RCC->PLL3DIVR; Rate(); }
}
int WinHwUsed;
uint32_t WinHw(uint32_t a) {
    uint32_t page = a & ~0x3FFu;
    if(!WinInISR) WinHwUsed = 1;
    if(page == DWT_BASE) {
        if(DWT->CYCCNT != Cyc) CycOff = DWT->CYCCNT - CycAt;    /* (the program set it) */
        CycAt = WinCycles(); DWT->CYCCNT = Cyc = CycAt + CycOff;
        return a;
    }
    WinHwSettle();
    if(page == LTDC_BASE) {
        LTDC->ISR &= ~LTDC->ICR; LTDC->ICR = 0; LTDC->SRCR = 0;
        uint32_t y = WinScanline(), v = LTDC->BPCR & 0x7FF, h = LTDC->AWCR & 0x7FF;
        LTDC->CPSR = y; LTDC->CDSR = (y > v && y <= h ? LTDC_CDSR_VDES | LTDC_CDSR_HDES : 0) | (y <= (LTDC->SSCR & 0x7FF) ? LTDC_CDSR_VSYNCS : 0);
    } else if(page == RCC_BASE) {
        uint32_t on = RCC->CR & (RCC_CR_HSION | RCC_CR_CSION | RCC_CR_HSI48ON | RCC_CR_HSEON | RCC_CR_PLL1ON | RCC_CR_PLL2ON | RCC_CR_PLL3ON), r = 0;
        if(on & RCC_CR_HSION) r |= RCC_CR_HSIRDY;
        if(on & RCC_CR_CSION) r |= RCC_CR_CSIRDY;
        if(on & RCC_CR_HSI48ON) r |= RCC_CR_HSI48RDY;
        r |= (on & (RCC_CR_HSEON | RCC_CR_PLL1ON | RCC_CR_PLL2ON | RCC_CR_PLL3ON)) << 1;
        RCC->CR = (RCC->CR & ~(RCC_CR_HSIRDY | RCC_CR_CSIRDY | RCC_CR_HSI48RDY | RCC_CR_HSERDY | RCC_CR_PLL1RDY | RCC_CR_PLL2RDY | RCC_CR_PLL3RDY)) | r;
    } else if(page == (RNG_BASE & ~0x3FFu)) {
        uint32_t v; OsRandom(&v, 4); RNG->DR = v; RNG->SR = RNG_SR_DRDY;     /* (Windows' own: what curl's keys are made from) */
    } else if((a & ~0xFFFu) == (SCS_BASE & ~0xFFFu)) {
        if(SysTick->CTRL & 1) { SysTick->VAL = SysTick->LOAD - WinCycles() % (SysTick->LOAD + 1); SysTick->CTRL |= SysTick_CTRL_COUNTFLAG_Msk; }
    } else if(a >= GPIOA_BASE && a < GPIOK_BASE + 0x400) {
        GPIO_TypeDef *g = (GPIO_TypeDef *)(uintptr_t)page;
        if(g->BSRR) { uint32_t v = g->BSRR; g->BSRR = 0; WinPins(g, v); }
    } else if(a < 0x40018000u) ((TIM_TypeDef *)(uintptr_t)page)->CNT = WinTimerIs((void *)(uintptr_t)page) ? WinTimerGet((void *)(uintptr_t)page) : ((TIM_TypeDef *)(uintptr_t)page)->CNT;
    return a;
}
static const cmm2win_services Services = {sizeof(Services), WinHw, &WinPrimask};
const cmm2win_services *WinHwServices(void) { return &Services; }
