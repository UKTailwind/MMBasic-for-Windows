/* The sound device: Windows' own mixer (WASAPI, shared), 44.1 kHz 16-bit stereo, which it turns into what the device takes.
   sound.c keeps a ring here filled (from the tick) and a thread of ours hands it on. With no device, or -mute, the ring is
   emptied by the clock, so that programs run just the same. -wav file keeps all that is played. */
#define UNICODE
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <stdio.h>
extern "C" {
#include "os.h"
}
#define RINGN 8192u
static uint32_t Ring[RINGN];
static volatile uint32_t RW, RR;                /* frames written, read (they run on; masked when used) */
static volatile int Device;                     /* the device is taking the frames */
static uint64_t ClockAt;                        /* with no device: up to when frames have been taken */
static HANDLE Wake;
static FILE *Wav; static uint32_t WavFrames;
static const CLSID kEnum = {0xBCDE0395, 0xE52F, 0x467C, {0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E}};
static const IID kIEnum = {0xA95664D2, 0x9614, 0x4F35, {0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6}};
static const IID kClient = {0x1CB9AD4C, 0xDBFA, 0x4C32, {0xB1, 0x78, 0xC2, 0xF5, 0x68, 0xA7, 0x03, 0xB2}};
static const IID kRender = {0xF294ACFC, 0x3146, 0x4483, {0xA7, 0xBF, 0xAD, 0xDC, 0xA7, 0xC2, 0x60, 0xE2}};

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
    MemoryBarrier();
    RW = RW + n;
    if(Wake) SetEvent(Wake);
}

/* one device, until it goes or the default one is another */
static void Play(IMMDeviceEnumerator *en) {
    IMMDevice *dev = NULL; IAudioClient *c = NULL; IAudioRenderClient *r = NULL; LPWSTR id = NULL; UINT32 size = 0;
    HANDLE ev = CreateEventW(NULL, FALSE, FALSE, NULL), w[2] = {ev, Wake}; int running = 0, idle = 0; uint64_t looked = OsMicros();
    WAVEFORMATEX f = {WAVE_FORMAT_PCM, 2, 44100, 44100 * 4, 4, 16, 0};
    if(en->GetDefaultAudioEndpoint(eRender, eConsole, &dev) == S_OK && dev->GetId(&id) == S_OK && dev->Activate(kClient, CLSCTX_ALL, NULL, (void **)&c) == S_OK &&
       c->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY, 200000, 0, &f, NULL) == S_OK &&
       c->SetEventHandle(ev) == S_OK && c->GetBufferSize(&size) == S_OK && c->GetService(kRender, (void **)&r) == S_OK) {
        Device = 1; OsLog("sound device open, %u frames", size);
        while(1) {
            UINT32 pad = 0; BYTE *p; uint32_t have = RW - RR;
            if(running || have) {
                if(c->GetCurrentPadding(&pad) != S_OK) break;
                uint32_t n = size - pad;
                if(!running && n > have) n = have;  /* the start: what there is */
                if(n) {
                    if(r->GetBuffer(n, &p) != S_OK) break;
                    uint32_t k = n < have ? n : have, *q = (uint32_t *)p;
                    for(uint32_t i = 0; i < k; i++) q[i] = Ring[(RR + i) & (RINGN - 1)];
                    memset(q + k, 0, (n - k) * 4);
                    RR = RR + k;
                    if(r->ReleaseBuffer(n, 0) != S_OK) break;
                    idle = k ? 0 : idle + 1;
                }
                if(!running) { if(c->Start() != S_OK) break; running = 1; idle = 0; }
                else if(idle > 100) { c->Stop(); c->Reset(); running = 0; }    /* about a second of nothing */
            }
            WaitForMultipleObjects(running ? 1 : 2, w, FALSE, running ? 200 : 1000);
            if(OsMicros() - looked > 1000000) {     /* has the user chosen another? */
                IMMDevice *d2 = NULL; LPWSTR i2 = NULL; int same = 1; looked = OsMicros();
                if(en->GetDefaultAudioEndpoint(eRender, eConsole, &d2) != S_OK) same = 0;
                else { if(d2->GetId(&i2) == S_OK) { same = !lstrcmpW(id, i2); CoTaskMemFree(i2); } d2->Release(); }
                if(!same) break;
            }
        }
        ClockAt = OsMicros(); Device = 0; OsLog("sound device closed");
    }
    if(r) r->Release();
    if(c) { c->Stop(); c->Release(); }
    if(id) CoTaskMemFree(id);
    if(dev) dev->Release();
    CloseHandle(ev);
}
static DWORD WINAPI Thread(void *) {
    IMMDeviceEnumerator *en = NULL;
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    if(CoCreateInstance(kEnum, NULL, CLSCTX_ALL, kIEnum, (void **)&en) != S_OK) return 0;
    for(;;) { Play(en); Sleep(500); }
}
void OsSoundOpen(void) {
    ClockAt = OsMicros();
    const char *n = OsOptionText("wav");
    if(n && *n) Wav = fopen(n, "wb");
    if(Wav) { static const char z[44] = {0}; fwrite(z, 1, 44, Wav); }
    if(OsOptionText("mute")) return;
    Wake = CreateEventW(NULL, FALSE, FALSE, NULL);
    CreateThread(NULL, 0, Thread, NULL, 0, NULL);
}

/* -wav: kept in memory by the tick (which may use no file), written by the thread below */
static uint32_t *Keep; static volatile uint32_t KW, KR; enum { KEEPN = 1 << 20 };
static DWORD WINAPI Writer(void *) {
    for(;;) {
        Sleep(100);
        uint32_t w = KW;
        while(KR != w) { uint32_t i = KR & (KEEPN - 1), n = w - KR; if(n > KEEPN - i) n = KEEPN - i; fwrite(Keep + i, 4, n, Wav); KR = KR + n; WavFrames += n; }
        uint32_t d = WavFrames * 4, h[11] = {0x46464952, d + 36, 0x45564157, 0x20746D66, 16, 0x00020001, 44100, 176400, 0x00100004, 0x61746164, d};
        fseek(Wav, 0, SEEK_SET); fwrite(h, 1, 44, Wav); fseek(Wav, 0, SEEK_END); fflush(Wav);
    }
}
void OsSoundKeep(const uint32_t *f, int n) {
    if(Keep && KW - KR + n <= KEEPN) { for(int i = 0; i < n; i++) Keep[(KW + i) & (KEEPN - 1)] = f[i]; MemoryBarrier(); KW = KW + n; }
}
void OsSoundKeepOpen(void) { if(Wav) { Keep = (uint32_t *)VirtualAlloc(NULL, KEEPN * 4, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); CreateThread(NULL, 0, Writer, NULL, 0, NULL); } }
