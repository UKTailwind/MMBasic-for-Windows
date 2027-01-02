/* The sound device, by SDL (PulseAudio, PipeWire or ALSA, whichever this PC has): 44.1 kHz 16-bit stereo, which SDL turns into what the device takes. sound.c keeps
   a ring here filled (from the tick), and SDL's thread takes from it. With no device, or -mute, the ring is emptied by the clock, so that programs run just the
   same. -wav file keeps all that is played. */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "os.h"
#include "lin.h"
#define RINGN 8192u
static uint32_t Ring[RINGN];
static volatile uint32_t RW, RR;                /* frames written, read (they run on; masked when used) */
static volatile int Device;                     /* the device is taking the frames */
static uint64_t ClockAt;                        /* with no device: up to when frames have been taken */
static FILE *Wav; static uint32_t WavFrames;

int OsSoundQueued(void) {
    if(!Device) {                               /* taken by the clock */
        uint64_t now = OsMicros(), n = (now - ClockAt) * 441 / 10000;
        if(n) {
            uint32_t have = RW - RR;
            RR = RR + (n < have ? (uint32_t)n : have);
            ClockAt = n < have ? ClockAt + n * 10000 / 441 : now;
        }
    }
    return (int)(RW - RR);
}
void OsSoundPut(const uint32_t *f, int n) {
    if(RW == RR && !Device) ClockAt = OsMicros();
    for(int i = 0; i < n; i++) Ring[(RW + i) & (RINGN - 1)] = f[i];
    __sync_synchronize();
    RW = RW + n;
}
static void Fill(void *u, Uint8 *p, int bytes) {        /* SDL's thread asks */
    uint32_t n = bytes / 4, have = RW - RR, k = n < have ? n : have, *q = (uint32_t *)p; (void)u;
    ORDER();
    for(uint32_t i = 0; i < k; i++) q[i] = Ring[(RR + i) & (RINGN - 1)];
    memset(q + k, 0, (n - k) * 4);
    __sync_synchronize();
    RR = RR + k;
}
static void *Thread(void *arg) {                /* one device, until it goes; SDL and the PC's mixer follow the one that is chosen */
    (void)arg;
    if(SDL_InitSubSystem(SDL_INIT_AUDIO)) { OsLog("no sound: %s", SDL_GetError()); return NULL; }
    for(int told = 0;; sleep(1)) {
        SDL_AudioSpec want = {.freq = 44100, .format = AUDIO_S16SYS, .channels = 2, .samples = 512, .callback = Fill}, got;
        SDL_AudioDeviceID d = SDL_OpenAudioDevice(NULL, 0, &want, &got, 0);
        if(!d) { if(!told++) OsLog("no sound device: %s", SDL_GetError()); continue; }
        told = 0; Device = 1; SDL_PauseAudioDevice(d, 0); OsLog("sound device open, %s, %d frames", SDL_GetCurrentAudioDriver(), got.samples);
        while(SDL_GetAudioDeviceStatus(d) == SDL_AUDIO_PLAYING) usleep(500000);
        ClockAt = OsMicros(); Device = 0; SDL_CloseAudioDevice(d); OsLog("sound device closed");
    }
    return NULL;
}
void OsSoundOpen(void) {
    ClockAt = OsMicros();
    const char *n = OsOptionText("wav");
    if(n && *n) Wav = fopen(n, "wbe");
    if(Wav) { static const char z[44] = {0}; fwrite(z, 1, 44, Wav); }
    if(OsOptionText("mute")) return;
#ifdef __aarch64__
    /* a Pi's headphone socket pulses when PipeWire sends it pieces of 128 or 256 frames (what SDL's 512 come to): 47 ms makes them 512. A Pi 3's chip takes up to 960
       frames at once: with 47 the driver is left with 24 to 100, now and then none (it warbles); with 93 about 1250, never under 890 */
    char model[64] = ""; FILE *mf = fopen("/proc/device-tree/model", "re");
    if(mf) { if(!fgets(model, sizeof model, mf)) *model = 0; fclose(mf); }
    setenv("PULSE_LATENCY_MSEC", strstr(model, "Raspberry Pi 3") ? "93" : "47", 0);
#endif
    extern int SoundAhead; const char *ms = getenv("PULSE_LATENCY_MSEC");   /* PipeWire takes a quarter of this at a time, often two together */
    int f = ms ? atoi(ms) * 441 / 20 + 256 : 0;
    if(f > SoundAhead) SoundAhead = f < (int)RINGN / 2 ? f : (int)RINGN / 2;
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_APP_NAME, "MMBasic"); SDL_SetHint(SDL_HINT_AUDIO_DEVICE_STREAM_NAME, "MMBasic"); SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    OsThread(Thread, NULL);
}

/* -wav: kept in memory by the tick (which may use no file), written by the thread below */
static uint32_t *Keep; static volatile uint32_t KW, KR; enum { KEEPN = 1 << 20 };
static void *Writer(void *arg) {
    (void)arg;
    for(;;) {
        usleep(100000);
        uint32_t w = KW;
        ORDER();
        while(KR != w) { uint32_t i = KR & (KEEPN - 1), n = w - KR; if(n > KEEPN - i) n = KEEPN - i; fwrite(Keep + i, 4, n, Wav); ORDER(); KR = KR + n; WavFrames += n; }
        uint32_t d = WavFrames * 4, h[11] = {0x46464952, d + 36, 0x45564157, 0x20746D66, 16, 0x00020001, 44100, 176400, 0x00100004, 0x61746164, d};
        fseek(Wav, 0, SEEK_SET); fwrite(h, 1, 44, Wav); fseek(Wav, 0, SEEK_END); fflush(Wav);
    }
    return NULL;
}
void OsSoundKeep(const uint32_t *f, int n) {
    if(Keep && KW - KR + n <= KEEPN) { for(int i = 0; i < n; i++) Keep[(KW + i) & (KEEPN - 1)] = f[i]; __sync_synchronize(); KW = KW + n; }
}
void OsSoundKeepOpen(void) { if(Wav && (Keep = malloc(KEEPN * 4)) != NULL) { memset(Keep, 0, KEEPN * 4); OsThread(Writer, NULL); } }
