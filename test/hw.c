/* hw.c: the chip's registers as a program for the CMM2 uses them (win/hw.c, tools/sdk/arm.py): test/hw.py builds and runs it.
   What each picture must be is worked out here from RM0433's rules, one pixel at a time. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "cmm2.h"
typedef struct { volatile uint32_t CR, ISR, IFCR, FGMAR, FGOR, BGMAR, BGOR, FGPFCCR, FGCOLR, BGPFCCR, BGCOLR, FGCMAR, BGCMAR, OPFCCR, OCOLR, OMAR, OOR, NLR, LWR, AMTCR; } D2;
#define D ((D2 *)0x52001000u)
#define DWT_CTRL (*(volatile uint32_t *)0xE0001000u)
#define DWT_CYCCNT (*(volatile uint32_t *)0xE0001004u)
#define DEMCR (*(volatile uint32_t *)0xE000EDFCu)
#define RNG_CR (*(volatile uint32_t *)0x48021800u)
#define RNG_SR (*(volatile uint32_t *)0x48021804u)
#define RNG_DR (*(volatile uint32_t *)0x48021808u)
#define LTDC_CPSR (*(volatile uint32_t *)0x50001044u)
#define LTDC_CDSR (*(volatile uint32_t *)0x50001048u)
#define LTDC_BPCR (*(volatile uint32_t *)0x5000100Cu)
#define LTDC_AWCR (*(volatile uint32_t *)0x50001010u)
#define TIM5_CR1 (*(volatile uint32_t *)0x40000C00u)
#define W 61
#define H 23
static uint32_t src[W * H * 2], bak[W * H * 2], dst[W * H * 2], want[W * H * 2], table[256];
static int bad, good;
static void check(const char *n, int ok) { if(ok) good++; else { bad++; printf("WRONG %s\n", n); } }
static void run(uint32_t mode) {
    D->IFCR = 0x3F; D->CR = mode << 16 | 1;
    uint32_t n = 0; while(D->CR & 1) if(++n > 10000000) { printf("DMA2D never ended\n"); exit(2); }
    check("the end-of-transfer flag", (D->ISR & 2) != 0); D->IFCR = 2; check("the flag cleared", !(D->ISR & 2));
}
static void same(const char *n, uint32_t bytes) { check(n, !memcmp(dst, want, bytes)); }
static uint32_t c565(uint32_t v) { uint32_t r = v >> 11 & 31, g = v >> 5 & 63, b = v & 31; return 0xFF000000u | (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2); }
static uint32_t to565(uint32_t c) { return (c >> 19 & 31) << 11 | (c >> 10 & 63) << 5 | (c >> 3 & 31); }
static uint32_t c4444(uint32_t v) { return (v >> 12) * 17u << 24 | (v >> 8 & 15) * 17u << 16 | (v >> 4 & 15) * 17u << 8 | (v & 15) * 17u; }
/* RM0433: am = af*ab/255; ao = af + ab - am; co = (cf*af + cb*ab - cb*am) / ao */
static uint32_t over(uint32_t f, uint32_t b) {
    uint32_t af = f >> 24, ab = b >> 24, am = af * ab / 255, ao = af + ab - am, o = ao << 24; int s;
    if(!ao) return 0;
    for(s = 0; s < 24; s += 8) { uint32_t cf = f >> s & 255, cb = b >> s & 255; o |= (cf * af + cb * ab - cb * am) / ao << s; }
    return o;
}
static int near(uint32_t a, uint32_t b, int by) { int s; for(s = 0; s < 32; s += 8) if(abs((int)(a >> s & 255) - (int)(b >> s & 255)) > by) return 0; return 1; }
static void noise(uint32_t *p, int n) { while(n--) *p++ = (uint32_t)rand() << 17 ^ (uint32_t)rand() << 8 ^ rand(); }
int main(int argc, char **argv) {
    int x, y, i, ok; uint16_t *s16 = (uint16_t *)src, *d16 = (uint16_t *)dst, *w16 = (uint16_t *)want, *b16 = (uint16_t *)bak; uint8_t *s8 = (uint8_t *)src, *d8 = (uint8_t *)dst, *w8 = (uint8_t *)want;
    noise(src, W * H * 2); noise(bak, W * H * 2);
    /* 1: a fill (register to memory), 16 bits, lines longer than the part filled */
    memset(dst, 0x11, sizeof dst); memset(want, 0x11, sizeof want);
    D->OPFCCR = 2; D->OCOLR = 0xABCD; D->OMAR = (uint32_t)(uintptr_t)d16; D->OOR = 20; D->NLR = W << 16 | H; run(3);
    for(y = 0; y < H; y++) for(x = 0; x < W; x++) w16[y * (W + 20) + x] = 0xABCD;
    same("a 16-bit fill", (W + 20) * H * 2);
    D->OPFCCR = 0; D->OCOLR = 0x80123456; D->OMAR = (uint32_t)(uintptr_t)dst; D->OOR = 0; D->NLR = W << 16 | H; run(3);
    for(i = 0; i < W * H; i++) want[i] = 0x80123456;
    same("a 32-bit fill", W * H * 4);
    /* 2: copies: 8 bits a pixel, and with line offsets on both sides */
    D->FGPFCCR = 5; D->FGMAR = (uint32_t)(uintptr_t)s8; D->FGOR = 3; D->OMAR = (uint32_t)(uintptr_t)d8; D->OOR = 7; D->NLR = W << 16 | H; run(0);
    for(y = 0; y < H; y++) for(x = 0; x < W; x++) w8[y * (W + 7) + x] = s8[y * (W + 3) + x];
    same("an 8-bit copy", (W + 7) * H);
    D->FGPFCCR = 2; D->FGMAR = (uint32_t)(uintptr_t)s16; D->FGOR = 0; D->OMAR = (uint32_t)(uintptr_t)d16; D->OOR = 0; run(0);
    same("a 16-bit copy", 0); check("a 16-bit copy", !memcmp(d16, s16, W * H * 2));
    /* 3: with a change of format */
    D->FGPFCCR = 2; D->OPFCCR = 0; run(1);
    for(i = 0; i < W * H; i++) want[i] = c565(s16[i]);
    same("RGB565 to ARGB8888", W * H * 4);
    D->FGPFCCR = 0; D->OPFCCR = 2; D->FGMAR = (uint32_t)(uintptr_t)src; run(1);
    for(i = 0; i < W * H; i++) w16[i] = to565(src[i]);
    same("ARGB8888 to RGB565", W * H * 2);
    D->FGPFCCR = 4; D->OPFCCR = 0; run(1);
    for(i = 0; i < W * H; i++) want[i] = c4444(s16[i]);
    same("ARGB4444 to ARGB8888", W * H * 4);
    /* 4: 8 bits through a colour table, given in both ways */
    noise(table, 256); D->FGCMAR = (uint32_t)(uintptr_t)table; D->FGPFCCR = 255 << 8 | 5; D->FGPFCCR |= 1 << 5; i = 0; while(D->FGPFCCR & 1 << 5) if(++i > 1000000) break;
    check("the colour table loaded", i < 1000000); D->OPFCCR = 0; run(1);
    for(i = 0; i < W * H; i++) want[i] = table[s8[i]];
    same("L8 through a loaded table", W * H * 4);
    for(i = 0; i < 256; i++) ((volatile uint32_t *)0x52001400u)[i] = table[i] ^ 0x00FFFFFF;
    run(1); for(i = 0; i < W * H; i++) want[i] = table[s8[i]] ^ 0x00FFFFFF;
    same("L8 through a table written by the program", W * H * 4);
    /* 5: blends */
    D->FGPFCCR = 0; D->BGPFCCR = 0; D->FGMAR = (uint32_t)(uintptr_t)src; D->BGMAR = (uint32_t)(uintptr_t)bak; D->BGOR = 0; run(2);
    for(ok = 1, i = 0; i < W * H; i++) if(!near(dst[i], over(src[i], bak[i]), 1)) ok = 0;
    check("ARGB8888 over ARGB8888", ok);
    D->FGPFCCR = 4; D->BGPFCCR = 2; D->OPFCCR = 2; run(2);
    for(ok = 1, i = 0; i < W * H; i++) { uint32_t w = over(c4444(s16[i]), c565(b16[i])); if(!near(c565(d16[i]), c565(to565(w)), 9)) ok = 0; }
    check("ARGB4444 over RGB565", ok);
    D->FGPFCCR = 9; D->FGCOLR = 0x00FF8000; D->OPFCCR = 0; D->BGPFCCR = 0; run(2);     /* a letter's shape (A8) in one colour */
    for(ok = 1, i = 0; i < W * H; i++) if(!near(dst[i], over((uint32_t)s8[i] << 24 | 0xFF8000, bak[i]), 1)) ok = 0;
    check("A8 in a colour over ARGB8888", ok);
    D->FGPFCCR = 0x80u << 24 | 1 << 16 | 2; D->BGPFCCR = 2; D->OPFCCR = 0; run(2);     /* half and half: the alpha given */
    for(ok = 1, i = 0; i < W * H; i++) if(!near(dst[i], over((c565(s16[i]) & 0xFFFFFF) | 0x80000000u, c565(b16[i])), 1)) ok = 0;
    check("RGB565 at half strength", ok);
    /* 6: the counters */
    DEMCR |= 1 << 24; DWT_CYCCNT = 0; DWT_CTRL |= 1; uint32_t a = DWT_CYCCNT; uint64_t t = cmm2->micros(); while(cmm2->micros() - t < 20000) { }
    uint32_t n = DWT_CYCCNT - a; printf("20 ms: %lu cycles\n", (unsigned long)n); check("the cycle counter", n > 20000u * 300 && n < 20000u * 700);
    RNG_CR |= 4; uint32_t r[8]; for(i = 0; i < 8; i++) { while(!(RNG_SR & 1)) { } r[i] = RNG_DR; } for(ok = 1, i = 1; i < 8; i++) if(r[i] == r[i - 1]) ok = 0;
    check("the random numbers", ok);
    /* 7: the display: where the beam is */
    uint32_t hi = 0, lo = 9999, vs = 0, top = (LTDC_BPCR & 0x7FF), end = LTDC_AWCR & 0x7FF; t = cmm2->micros();
    while(cmm2->micros() - t < 100000) { uint32_t l = LTDC_CPSR & 0xFFFF; if(l > hi) hi = l; if(l < lo) lo = l; if(!(LTDC_CDSR & 1)) vs++; }
    printf("lines %lu to %lu, picture %lu to %lu\n", (unsigned long)lo, (unsigned long)hi, (unsigned long)top, (unsigned long)end); check("the beam's line", lo < top && hi >= end && end > 200);
    check("the picture's end seen", vs > 0);
    /* 8: the processor's own instructions */
    uint32_t v, w; __asm volatile("rev %0, %1" : "=r"(v) : "r"(0x11223344u)); check("rev", v == 0x44332211u);
    __asm volatile("clz %0, %1" : "=r"(v) : "r"(0x00010000u)); check("clz", v == 15);
    __asm volatile("rbit %0, %1" : "=r"(v) : "r"(0x00000001u)); check("rbit", v == 0x80000000u);
    __asm volatile("ssat %0, #16, %1" : "=r"(v) : "r"(100000)); check("ssat", v == 32767);
    __asm volatile("umull %0, %1, %2, %3" : "=&r"(v), "=&r"(w) : "r"(0xFFFFFFFFu), "r"(0xFFFFFFFFu)); check("umull", v == 1 && w == 0xFFFFFFFEu);
    __asm volatile("dsb\n isb"); __asm volatile("mrs %0, primask\n cpsid i" : "=r"(v)); __asm volatile("mrs %0, primask" : "=r"(w)); __asm volatile("msr primask, %0" :: "r"(v)); check("cpsid", !(v & 1) && (w & 1));
    printf("%d right, %d wrong\n", good, bad); return bad != 0;
}
