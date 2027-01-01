/* The sound: the CMM2's own, as a G3 sends it to its HDMI chip. TIM4's interrupt makes a sample a tick (Audio_Interrupt),
   HdmiAudio.c turns that into frames at 44.1 kHz, a half (128) at a time, and here they go to the sound device (os_snd.cpp).
   The device's need sets the pace: the timer is run just as fast as frames are wanted, about 20 ms ahead. */
#include "main.h"
#include "os.h"
#include "HdmiAudio.h"
#include <string.h>
#define HALF 128
int SoundAhead = 900;                           /* frames kept queued for the device's thread (lin/os_snd.c: more where the device takes more at once) */
#define HA_BUF ((uint32_t *)0x30047000)         /* (HdmiAudio.c's) */
extern void TIM4_IRQHandler(void), DMA1_Stream0_IRQHandler(void), DMA1_Stream1_IRQHandler(void);
static int half, idle = 1000, streamN; static uint32_t acc;

/* a program's or PLAY TTS's stream (Audio.c, DACDMAStart): TIM4 moves its DMA on by a frame */
static void StreamStep(void) {
    if(!streamN) streamN = DMA1_Stream0->NDTR;
    DMA1_Stream0->NDTR--;
    if(DMA1_Stream0->NDTR == (uint32_t)streamN / 2) { DMA1->LISR = DMA_LISR_HTIF0; DMA1_Stream0_IRQHandler(); }
    else if(DMA1_Stream0->NDTR == 0) { DMA1_Stream0->NDTR = streamN; DMA1->LISR = DMA_LISR_TCIF0; DMA1_Stream0_IRQHandler(); }
}
static void Half(void) {
    int it;
    for(int i = 0; i < HALF; i++) {             /* 5440: what a tick at 44.1 kHz counts (2 x HdmiK) */
        for(acc += 5440; ; ) {
            uint32_t per = (TIM4->PSC + 1) * (TIM4->ARR + 1);
            if(!WinTimerOn(TIM4, &it) || per < 100) { acc = 0; break; }
            if(acc < per) break;
            acc -= per;
            if(it) TIM4_IRQHandler();
            if(DMA1_Stream0->CR & DMA_SxCR_EN) StreamStep(); else streamN = 0;
        }
    }
    DMA1->LISR = half ? DMA_LISR_TCIF1 : DMA_LISR_HTIF1;
    DMA1_Stream1_IRQHandler();
    OsSoundKeep(HA_BUF + (half ? HALF : 0), HALF);
    OsSoundPut(HA_BUF + (half ? HALF : 0), HALF);
    half = !half;
}
/* Evenly: a half (2.9 ms of sound) every 2 ms until enough is queued, however much the device took at once. Made all at once, a MOD file's two
   buffers (512 frames each) would both be played before the program could refill one: one is heard again. Faster only when the queue runs low. */
void SoundTick(void) {
    static uint64_t last; static int owed;      /* (microseconds) */
    static const uint32_t none[HALF];
    int it, q;
    if(!HdmiRate) return;
    if(WinTimerOn(TIM4, &it)) {
        if(idle > 200) while(OsSoundQueued() < SoundAhead) OsSoundPut(none, HALF);      /* from nothing: no gap after its first frames */
        idle = 0;
    } else if(++idle > 200) return;             /* (silence sent for a while, then nothing) */
    uint64_t now = OsMicros(), d = now - last;
    last = now; q = OsSoundQueued();
    owed += d < 4000 ? (int)d : 4000;
    if(owed > (q < 2 * HALF ? 4000 : 2000)) owed = q < 2 * HALF ? 4000 : 2000;
    for(int need; q < SoundAhead && owed >= (need = q < 2 * HALF ? 1000 : 2000); q += HALF) { Half(); owed -= need; }
}
void SoundReset(void) { half = streamN = 0; acc = 0; idle = 1000; }

/* the DACs: their values are only kept */
static void Dac(uint32_t v) { DAC1->DHR12RD = v; DAC1->DHR12R1 = DAC1->DOR1 = v & 0xFFF; DAC1->DHR12R2 = DAC1->DOR2 = v >> 16 & 0xFFF; }
HAL_StatusTypeDef HAL_DAC_SetValue(DAC_HandleTypeDef *h, uint32_t ch, uint32_t align, uint32_t v) {
    (void)h; (void)align;
    Dac(ch == DAC_CHANNEL_1 ? (DAC1->DHR12RD & 0xFFFF0000) | v : (DAC1->DHR12RD & 0xFFFF) | v << 16);
    return HAL_OK;
}
HAL_StatusTypeDef HAL_DACEx_DualSetValue(DAC_HandleTypeDef *h, uint32_t align, uint32_t d1, uint32_t d2) { (void)h; (void)align; Dac(d1 | d2 << 16); return HAL_OK; }
uint32_t HAL_DAC_GetValue(const DAC_HandleTypeDef *h, uint32_t ch) { (void)h; return (ch == DAC_CHANNEL_1 ? DAC1->DHR12RD : DAC1->DHR12RD >> 16) & 0xFFF; }
void HAL_RCCEx_GetPLL1ClockFreq(PLL1_ClocksTypeDef *c) { c->PLL1_P_Frequency = 480000000; c->PLL1_Q_Frequency = 48000000; c->PLL1_R_Frequency = 240000000; }
