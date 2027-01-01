/* The window: the picture, the keyboard, the mouse, the clipboard, full screen; win/os_win.cpp for Linux, with SDL. The program's first thread has the window and
   does all that is asked of SDL. The interrupt, a signal's handler, hands over each frame (OsFrameBegin, OsFrameEnd) and takes what was typed (OsInputGet); what
   it asks of the window it leaves for that thread, and wakes a helper that wakes SDL: a handler may call nothing of SDL's. */
#include <SDL.h>
#include <SDL_syswm.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/mman.h>
#include <unistd.h>
#include "os.h"
#include "lin.h"
#include "keys.h"

static SDL_Window *Win; static SDL_Renderer *Card; static Uint32 AskEvent; static int Bare;     /* (Bare: no desktop, the whole monitor is the picture) */
static volatile int FullScreen, Active, PointerWanted = 1;
static int NatW = 800, NatH = 600, Sized, Redraw = 1;           /* the picture in square pixels; sized by hand */
static uint64_t Ms(void) { return OsMicros() / 1000; }

/* ---- the helper ---- */
static volatile uint32_t Asks; static volatile int Pushed;
static void Ask(void) { OsWake(&Asks); }
static void *Helper(void *arg) {
    (void)arg;
    for(uint32_t was = 0;;) {
        while(Asks == was) OsWaitFor(&Asks, was, 10000);
        was = Asks;
        if(!__atomic_exchange_n(&Pushed, 1, __ATOMIC_SEQ_CST)) { SDL_Event e; SDL_zero(e); e.type = AskEvent; if(SDL_PushEvent(&e) < 1) { Pushed = 0; usleep(2000); OsWake(&Asks); } }
    }
    return NULL;
}

/* ---- frames ---- */
static OsFrame Next, Last; static uint8_t *Raw, *Old; static uint32_t RawSize, OldSize, *Pix, PixSize; static volatile int FrameNew;
static int FrameLock;                           /* 1: this thread has it; 2: the handler (still so when it begins again: a reset or a fault left it) */
static int Lock(int who) { int free = 0; return __atomic_compare_exchange_n(&FrameLock, &free, who, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED) || free == who; }
static void Unlock(void) { __atomic_store_n(&FrameLock, 0, __ATOMIC_RELEASE); }
int OsFrameBegin(OsFrame *f, uint32_t bytes) {  /* 1: copy bytes to f->raw, then OsFrameEnd; 0: the last is still being made */
    if(!Win || !Lock(2)) return 0;
    if(bytes > RawSize) {
        if(Raw) munmap(Raw, RawSize);
        Raw = mmap(NULL, bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); RawSize = bytes;
        if(Raw == MAP_FAILED) Raw = NULL, RawSize = 0;
    }
    if(!Raw) { Unlock(); return 0; }
    f->raw = Raw; f->bytes = bytes;
    return 1;
}
void OsFrameEnd(const OsFrame *f) { Next = *f; FrameNew = 1; Unlock(); Ask(); }

static inline uint32_t Px565(uint32_t p) { uint32_t r = p >> 11 & 31, g = p >> 5 & 63, b = p & 31; return (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2); }
static inline uint32_t Over4444(uint32_t back, uint32_t p) {
    uint32_t a = p >> 12, o = 0;
    if(a == 15) return (p >> 8 & 15) * 0x110000 | (p >> 4 & 15) * 0x1100 | (p & 15) * 0x11;
    if(!a) return back;
    for(int s = 16, q = 8; s >= 0; s -= 8, q -= 4) o |= (((p >> q & 15) * 17 * a + (back >> s & 255) * (15 - a)) / 15) << s;
    return o;
}
static int Rows(const OsFrame *f, const uint8_t *was, int *y0, int *y1) {       /* the rows of a frame that differ from the one before, y0 to y1 - 1 */
    uint32_t n = f->kind == OSK_L8 ? f->w : f->kind == OSK_565 || f->kind == OSK_4444X2 ? f->w * 2 : f->w * 4, two = f->kind == OSK_4444X2 ? n * f->h : 0; int a = 0, b = f->h;
#define SAME(y) (!memcmp(was + n * (y), f->raw + n * (y), n) && (!two || !memcmp(was + two + n * (y), f->raw + two + n * (y), n)))
    while(a < b && SAME(a)) a++;
    while(b > a && SAME(b - 1)) b--;
    *y0 = a; *y1 = b;
    return a < b;
}
static int Convert(int *w, int *h, int *y0, int *y1) {      /* the frame as 32-bit pixels, and which of its rows are new; 0: as it was */
    static uint32_t t565[65536]; static int made;
    if(!made) { for(int i = 0; i < 65536; i++) t565[i] = Px565(i); made = 1; }
    while(!Lock(1)) usleep(100);
    OsFrame f = Next; int ok = FrameNew && f.raw && f.w > 0 && f.h > 0;
    FrameNew = 0;
    if(ok) {
        *y0 = 0; *y1 = f.h;
        if(f.w == Last.w && f.h == Last.h && f.kind == Last.kind && f.bytes == Last.bytes && f.back == Last.back && !memcmp(f.clut, Last.clut, sizeof(f.clut)) && OldSize >= f.bytes) ok = Rows(&f, Old, y0, y1);
        if(ok) {                                /* the two buffers change places: the next is copied over the old one */
            uint8_t *t = Raw; uint32_t n = RawSize;
            Raw = Old; RawSize = OldSize; Old = t; OldSize = n;
            Next.raw = NULL; Last = f; Last.raw = Old;
        }
    }
    Unlock();
    *w = Last.w; *h = Last.h;
    if(!ok) return 0;
    uint32_t n = (uint32_t)Last.w * Last.h;
    if(n > PixSize) { free(Pix); Pix = malloc((size_t)n * 4); PixSize = n; }
    const uint8_t *p = Old; uint32_t *d = Pix, from = (uint32_t)Last.w * *y0, to = (uint32_t)Last.w * *y1;
    if(Last.kind == OSK_L8) for(uint32_t i = from; i < to; i++) d[i] = Last.clut[p[i]];
    else if(Last.kind == OSK_565) { const uint16_t *q = (const uint16_t *)p; for(uint32_t i = from; i < to; i++) d[i] = t565[q[i]]; }
    else if(Last.kind == OSK_4444X2) {
        const uint16_t *a = (const uint16_t *)p, *b = a + n; uint32_t back = Last.back & 0xFFFFFF;
        for(uint32_t i = from; i < to; i++) d[i] = Over4444(Over4444(back, a[i]), b[i]);
    } else memcpy(d + from, p + from * 4, (size_t)(to - from) * 4);
    return 1;
}

/* where the picture is in the window: as large as fits, its shape kept */
typedef struct { float left, top, right, bottom; } Rect;
static void PlaceIn(int cw, int ch, Rect *r) {
    double s = fmin((double)cw / NatW, (double)ch / NatH);
    if(s >= 1 && s - floor(s) < 0.02) s = floor(s);
    double w = floor(NatW * s + 0.5), h = floor(NatH * s + 0.5), x = floor((cw - w) / 2), y = floor((ch - h) / 2);
    r->left = x; r->top = y; r->right = x + w; r->bottom = y + h;
}
static void Where(Rect *r) { int w, h; SDL_GetWindowSize(Win, &w, &h); PlaceIn(w, h, r); }

/* a line over the picture, for 5 s: in MMBasic's own letters */
extern const unsigned char font1[];             /* (width, height, first letter, how many, then their bits) */
static struct { char t[200]; uint64_t at, last; uint32_t *px; int w, h; SDL_Texture *tex; } Note;
static void NoteMake(int cw, int ch) {          /* as large as the window allows, in as many lines as it needs */
    int fw = font1[0], fh = font1[1], k = ch / 480 + 1, across, lines = 1, wide = 0, n = 0; char t[200];
    while(k > 1 && (int)strlen(Note.t) * fw * k > cw * 3 / 4) k--;
    across = cw / (fw * k) - 4; if(across < 12) across = 12;
    strcpy(t, Note.t);
    for(int i = 0, sp = -1; t[i]; i++) { if(t[i] == ' ') sp = i; n++; if(n > across && sp >= 0) { t[sp] = '\n'; n = i - sp; lines++; sp = -1; } }
    n = 0; for(char *c = t;; c++) if(!*c || *c == '\n') { if(n > wide) wide = n; n = 0; if(!*c) break; } else n++;
    int w = (wide + 2) * fw * k, h = (lines * fh + fh) * k, y = fh / 2;
    free(Note.px); Note.px = malloc((size_t)w * h * 4); Note.w = w; Note.h = h;
    for(int i = 0; i < w * h; i++) Note.px[i] = 0xE1202020;
    for(char *c = t; *c; y += fh) {
        int len = strcspn(c, "\n"), x = (w / k - len * fw) / 2;
        for(; len--; c++, x += fw) {
            const unsigned char *g = font1 + 4 + ((unsigned char)*c - font1[2]) * (fw * fh / 8);
            for(int b = 0; b < fw * fh; b++) if(g[b >> 3] & 0x80 >> (b & 7)) for(int i = 0; i < k * k; i++) Note.px[((y + b / fw) * k + i / k) * w + (x + b % fw) * k + i % k] = 0xFFFFFFFF;
        }
        if(*c) c++;
    }
}
static void NoteHide(void) { if(*Note.t) { *Note.t = 0; free(Note.px); Note.px = NULL; if(Note.tex) SDL_DestroyTexture(Note.tex); Note.tex = NULL; Redraw = 1; } }
static void NoteShow(const char *t) { NoteHide(); if(!Active) return; strcpy(Note.t, t); Note.at = Ms(); Redraw = 1; }

/* The picture is made the window's size here and given to X as it is, with nothing of a graphics card's driver: with -software, and where SDL finds no card that
   draws. Enlarged, a pixel stays sharp: only where one ends within a pixel of the screen are the two mixed. Made smaller, neighbours are mixed. Only the rows that
   changed are made and shown. */
typedef struct { int from; uint32_t part; } Step;           /* for one of the screen's: which of the picture's, and how much of the next one, of 256 */
static void Steps(Step *s, int n, int from) {
    double k = (double)n / from;
    for(int i = 0; i < n; i++) {
        double p = (i + 0.5) / k - 0.5; int a = (int)floor(p); double f = p - a;
        if(k > 1) f = fmin(1, fmax(0, (f - 0.5) * k + 0.5));
        uint32_t t = (uint32_t)(f * 256 + 0.5);
        if(t == 256) a++, t = 0;
        if(a < 0) a = 0, t = 0;
        if(a >= from - 1) a = from - 1, t = 0;
        s[i].from = a; s[i].part = t;
    }
}
static inline uint32_t Mix(uint32_t a, uint32_t b, uint32_t t) {
    return ((((a & 0xFF00FF) * (256 - t) + (b & 0xFF00FF) * t) >> 8) & 0xFF00FF) | ((((a & 0xFF00) * (256 - t) + (b & 0xFF00) * t) >> 8) & 0xFF00);
}
__attribute__((optimize("O3"))) static void MixRows(uint32_t *restrict d, const uint32_t *restrict p, const uint32_t *restrict q, int n, uint32_t t) {     /* (the compiler does many at a time) */
    uint8_t *restrict o = (uint8_t *)d; const uint8_t *restrict x = (const uint8_t *)p, *restrict y = (const uint8_t *)q; uint16_t a = 256 - t, b = t;
    for(int i = 0; i < n * 4; i++) o[i] = (uint16_t)(x[i] * a + y[i] * b) >> 8;
}
static struct { uint32_t *px, *row[2]; int have[2]; Step *x, *y; int *mixed, mixes, times, pw, ph, w, h; } V;
static int ShownFor(int pw, int ph, int w, int h) {
    free(V.px); free(V.row[0]); free(V.row[1]); free(V.x); free(V.y); free(V.mixed); memset(&V, 0, sizeof(V));
    V.px = malloc((size_t)pw * ph * 4); V.row[0] = malloc(pw * 4 + 64); V.row[1] = malloc(pw * 4 + 64); V.mixed = malloc(pw * sizeof(int)); V.x = malloc(pw * sizeof(Step)); V.y = malloc(ph * sizeof(Step));
    if(!V.px || !V.row[0] || !V.row[1] || !V.mixed || !V.x || !V.y) return 0;
    V.pw = pw; V.ph = ph; V.w = w; V.h = h;
    Steps(V.x, pw, w); Steps(V.y, ph, h);
    V.times = pw % w ? 0 : pw / w;
    for(int i = 0; i < pw; i++) if(V.x[i].part) V.mixed[V.mixes++] = i;
    return 1;
}
static const uint32_t *Widened(int y, int keep) {           /* the picture's row y at the screen's width; the row `keep` stays */
    if(V.have[0] == y) return V.row[0];
    if(V.have[1] == y) return V.row[1];
    int k = V.have[0] == keep; const uint32_t *s = Pix + (size_t)y * V.w; uint32_t *d = V.row[k]; const Step *x = V.x;
    V.have[k] = y;
    if(V.pw == V.w) memcpy(d, s, V.pw * 4);
    else if(V.times) for(int i = 0; i < V.w; i++) for(int j = 0; j < V.times; j++) *d++ = s[i];
    else {
        for(int i = 0; i < V.pw; i++) d[i] = s[x[i].from];
        for(int j = 0; j < V.mixes; j++) { int i = V.mixed[j]; const uint32_t *p = s + x[i].from; d[i] = Mix(p[0], p[1], x[i].part); }
    }
    return V.row[k];
}
static void Make(int y0, int y1, int *top, int *end) {      /* the screen's rows that the picture's rows y0 to y1 - 1 are in: top to end - 1 */
    int a = 0, b;
    while(a < V.ph && V.y[a].from + (V.y[a].part != 0) < y0) a++;
    for(b = a; b < V.ph && V.y[b].from < y1; b++) ;
    *top = a; *end = b; V.have[0] = V.have[1] = -1;
    for(int i = a; i < b; i++) {
        uint32_t *d = V.px + (size_t)i * V.pw; int y = V.y[i].from; uint32_t t = V.y[i].part; const uint32_t *p = Widened(y, -2);
        if(!t) memcpy(d, p, V.pw * 4); else MixRows(d, p, Widened(y + 1, y), V.pw, t);
    }
}
static struct { double make, show, most; int n, gap[5]; } Spent;    /* -testdraw: the time it takes, in the log, and how far apart the frames were */
static void Spend(uint64_t a, uint64_t b, uint64_t c) {
    static uint64_t since, was; double all = (c - a) / 1000.0, g = (c - was) / 1000.0;
    Spent.gap[g < 10 ? 0 : g < 15 ? 1 : g < 19 ? 2 : g < 30 ? 3 : 4]++; was = c;
    Spent.make += (b - a) / 1000.0; Spent.show += (c - b) / 1000.0; Spent.n++; if(all > Spent.most) Spent.most = all;
    if(c - since < 1000000) return;
    if(since && OsOptionText("testdraw")) OsLog("drawn %d in %.0f ms: made in %.2f, shown in %.2f, the longest %.2f ms; apart under 10 ms %d, 15 %d, 19 %d, 30 %d, more %d", Spent.n, (c - since) / 1000.0, Spent.make / Spent.n, Spent.show / Spent.n, Spent.most,
        Spent.gap[0], Spent.gap[1], Spent.gap[2], Spent.gap[3], Spent.gap[4]);
    since = c; memset(&Spent, 0, sizeof(Spent));
}
static void DrawHere(void) {
    static int cw, ch; static SDL_Surface *was; int w, h, y0 = 0, y1 = 0, top = 0, end = 0; uint64_t a = OsMicros(); int changed = Convert(&w, &h, &y0, &y1);
    if(!w || !h || (!changed && !Redraw)) return;
    SDL_Surface *s = SDL_GetWindowSurface(Win);             /* (another one when the window has changed its size) */
    if(!s || s->w < 1 || s->h < 1) return;
    int all = Redraw || s != was || s->w != cw || s->h != ch; Rect r; PlaceIn(s->w, s->h, &r);
    int x = (int)r.left, y = (int)r.top, pw = (int)(r.right - r.left), ph = (int)(r.bottom - r.top);
    was = s; cw = s->w; ch = s->h; Redraw = 0;
    if(pw < 1 || ph < 1) return;
    if(pw != V.pw || ph != V.ph || w != V.w || h != V.h) { if(!ShownFor(pw, ph, w, h)) return; changed = all = 1; y0 = 0; y1 = h; }
    if(changed) Make(y0, y1, &top, &end);
    if(all) top = 0, end = ph;
    uint64_t b = OsMicros(); SDL_Rect u = {x, y + top, pw, end - top};
    if(all) SDL_FillRect(s, NULL, 0), u = (SDL_Rect){0, 0, cw, ch};
    Uint32 f = s->format->format; uint8_t *to = (uint8_t *)s->pixels + (y + top) * s->pitch + x * s->format->BytesPerPixel; const uint32_t *from = V.px + (size_t)top * pw;
    if(f == SDL_PIXELFORMAT_RGB888 || f == SDL_PIXELFORMAT_ARGB8888) for(int i = top; i < end; i++, to += s->pitch, from += pw) memcpy(to, from, pw * 4);
    else SDL_ConvertPixels(pw, end - top, SDL_PIXELFORMAT_RGB888, from, pw * 4, f, to, s->pitch);
    if(*Note.t) {
        if(!Note.px || all) NoteMake(cw, ch);
        int nx = (cw - Note.w) / 2, ny = ch - Note.h - Note.h / 2 / (Note.h / 12 + 1) - 8, n = Note.w, cut = nx < 0 ? -nx : 0; if(ny < 0) ny = 0;
        if(n - cut > cw) n = cw + cut;
        for(int i = 0; i < Note.h && ny + i < ch; i++) SDL_ConvertPixels(n - cut, 1, SDL_PIXELFORMAT_RGB888, Note.px + i * Note.w + cut, Note.w * 4, f, (uint8_t *)s->pixels + (ny + i) * s->pitch + (nx + cut) * s->format->BytesPerPixel, s->pitch);
        SDL_UpdateWindowSurface(Win);
    } else SDL_UpdateWindowSurfaceRects(Win, &u, 1);
    Spend(a, b, OsMicros());
}
/* The graphics card draws it, which takes less of the processor's time. 0: it gave up, and the picture is drawn as above */
static int DrawCard(void) {
    static SDL_Texture *bm, *big; static int bw, bh, bigk; static uint64_t last;
    int w, h, y0, y1, cw, ch; uint64_t a = OsMicros(); int changed = Convert(&w, &h, &y0, &y1), bad = 0;
    if(!w || !h || (!changed && !Redraw && Ms() - last < 1000)) return 1;
    if(SDL_GetRendererOutputSize(Card, &cw, &ch) || cw < 1 || ch < 1) return 1;
    Redraw = 0; last = Ms();
    if(!bm || bw != w || bh != h) {
        if(bm) SDL_DestroyTexture(bm);
        if(big) SDL_DestroyTexture(big);
        big = NULL; bw = w; bh = h; y0 = 0; y1 = h; changed = 1;
        if((bm = SDL_CreateTexture(Card, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h)) == NULL) return 0;
        SDL_SetTextureBlendMode(bm, SDL_BLENDMODE_NONE);
    }
    if(changed) { SDL_Rect u = {0, y0, w, y1 - y0}; bad |= SDL_UpdateTexture(bm, &u, Pix + (size_t)y0 * w, w * 4); }
    Rect r; PlaceIn(cw, ch, &r);
    SDL_FRect at = {r.left, r.top, r.right - r.left, r.bottom - r.top}; float sx = at.w / w, sy = at.h / h; int whole = sx == floorf(sx) && sy == floorf(sy);
    SDL_Texture *from = bm;
    SDL_SetTextureScaleMode(bm, whole || (sx > 1 && sy > 1) ? SDL_ScaleModeNearest : SDL_ScaleModeLinear);
    if(!whole && sx > 1 && sy > 1) {            /* sharp at any size: each pixel made a whole number larger, then the rest smoothly */
        int k = (int)ceilf(fmaxf(sx, sy)); if(k > 4) k = 4;
        if(big && bigk != k) SDL_DestroyTexture(big), big = NULL;
        if(!big && (big = SDL_CreateTexture(Card, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, w * k, h * k)) != NULL) { SDL_SetTextureScaleMode(big, SDL_ScaleModeLinear); SDL_SetTextureBlendMode(big, SDL_BLENDMODE_NONE); }
        bigk = k;
        if(big && !SDL_SetRenderTarget(Card, big)) { bad |= SDL_RenderCopy(Card, bm, NULL, NULL); SDL_SetRenderTarget(Card, NULL); from = big; }
    }
    uint64_t b = OsMicros();
    SDL_SetRenderDrawColor(Card, 0, 0, 0, 255); bad |= SDL_RenderClear(Card); bad |= SDL_RenderCopyF(Card, from, NULL, &at);
    if(*Note.t) {
        if(!Note.tex) { NoteMake(cw, ch); Note.tex = SDL_CreateTexture(Card, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, Note.w, Note.h); if(Note.tex) SDL_UpdateTexture(Note.tex, NULL, Note.px, Note.w * 4), SDL_SetTextureBlendMode(Note.tex, SDL_BLENDMODE_BLEND); }
        SDL_Rect n = {(cw - Note.w) / 2, ch - Note.h - 14, Note.w, Note.h}; if(Note.tex) SDL_RenderCopy(Card, Note.tex, NULL, &n);
    }
    SDL_RenderPresent(Card); Spend(a, b, OsMicros());
    if(bad) OsLog("the graphics card: %s", SDL_GetError());
    return !bad;
}
static void DrawIt(void) {
    if(SDL_GetWindowFlags(Win) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN)) return;
    if(Card && !DrawCard()) { SDL_DestroyRenderer(Card); Card = NULL; Note.tex = NULL; Redraw = 1; OsLog("the picture is drawn without the graphics card"); }
    if(!Card) DrawHere();
}
static void CardOpen(void) {
    SDL_RendererInfo i; const unsigned char *(*name)(unsigned) = NULL; const char *n = "";
    SDL_SetHint(SDL_HINT_FRAMEBUFFER_ACCELERATION, "0");    /* (DrawHere's surface is X's own memory) */
    if(!OsOptionText("software") && !OsOptionText("gdi")) Card = SDL_CreateRenderer(Win, -1, SDL_RENDERER_ACCELERATED);
    if(!Card || SDL_GetRendererInfo(Card, &i)) { OsLog("the picture is drawn without a graphics card"); return; }
    if(!strncmp(i.name, "opengl", 6)) name = SDL_GL_GetProcAddress("glGetString");
    if(name && (n = (const char *)name(0x1F01)) == NULL) n = "";
    if(!OsOptionText("card") && (strcasestr(n, "llvmpipe") || strcasestr(n, "softpipe") || strcasestr(n, "swiftshader") || strcasestr(n, "software"))) {
        SDL_DestroyRenderer(Card); Card = NULL; OsLog("the picture is drawn without a graphics card (%s)", n); return;
    }
    OsLog("the picture is drawn by %s, %s", i.name, n);
}

/* ---- the window's size ---- */
static int Limit(int x, int lo, int hi) { if(x > hi) x = hi; return x < lo ? lo : x; }
static int Border[4], Bordered; static uint64_t SetAt;      /* its title and edges: top, left, bottom, right; when its size was last set here */
static void Borders(void) {                      /* (all of them 0: not known, before the window is there and with some desktops) */
    Bordered = !SDL_GetWindowBordersSize(Win, &Border[0], &Border[1], &Border[2], &Border[3]) && (Border[0] | Border[1] | Border[2] | Border[3]);
    if(!Bordered) Border[0] = 40, Border[1] = Border[2] = Border[3] = 4;
}
static uint64_t Left;                           /* full screen was left then: in a moment the window gets the size of the picture that there is now */
static void SizeFor(int natw, int nath) {       /* the largest whole number of times at which the window, its title and the desktop's bars all show; else made just small enough */
    SDL_Rect u = {0, 0, 1024, 768}; int d = SDL_GetWindowDisplayIndex(Win), tw, th, w, h, x, y, ow, oh; const char *t = OsOptionText("monitor");
    if(Bare) return;
    SDL_GetDisplayUsableBounds(d < 0 ? 0 : d, &u); Borders();
    if(t && sscanf(t, "%dx%d", &tw, &th) == 2) { u = (SDL_Rect){0, 0, tw, th - 48}; Border[0] = 31; Border[1] = Border[2] = Border[3] = 8; }      /* -monitor 1280x720: sized as for that one, for tests */
    int aw = u.w - Border[1] - Border[3], ah = u.h - Border[0] - Border[2], k = (int)fmin((double)aw / natw, (double)ah / nath);
    if(k >= 1) w = natw * k, h = nath * k;
    else { double s = fmin(1.0, fmin((double)aw / natw, (double)ah / nath)); w = (int)(natw * s); h = (int)(nath * s); }
    SDL_GetWindowPosition(Win, &x, &y); SDL_GetWindowSize(Win, &ow, &oh);
    x = Limit(x + (ow - w) / 2, u.x + Border[1], u.x + u.w - Border[3] - w); y = Limit(y + (oh - h) / 2, u.y + Border[0], u.y + u.h - Border[2] - h);
    OsLog("picture %d x %d, window %d x %d inside, %d x %d outside", natw, nath, w, h, w + Border[1] + Border[3], h + Border[0] + Border[2]);
    SetAt = Ms();
    if(w != ow || h != oh) { SDL_SetWindowSize(Win, w, h); SDL_SetWindowPosition(Win, x, y); }
}
/* where it is put is kept: its middle, and its size if that was chosen too */
static uint64_t PlacedAt;
static void PlaceKeep(void) {
    char t[80]; int x, y, w, h, n;
    PlacedAt = 0;
    if(Bare || FullScreen || SDL_GetWindowFlags(Win) & (SDL_WINDOW_MAXIMIZED | SDL_WINDOW_MINIMIZED)) return;
    SDL_GetWindowPosition(Win, &x, &y); SDL_GetWindowSize(Win, &w, &h);
    n = sprintf(t, "%d,%d", x + w / 2, y + h / 2);
    if(Sized) sprintf(t + n, ",%d,%d", w, h);
    if(strcmp(t, WinSettingText("window"))) WinSettingTextPut("window", t);
}
static int PlaceAsKept(int *x, int *y, int *w, int *h) {
    int n = sscanf(WinSettingText("window"), "%d,%d,%d,%d", x, y, w, h); SDL_Rect b;
    if(n < 2) return 0;
    for(int i = 0; i < SDL_GetNumVideoDisplays(); i++) if(!SDL_GetDisplayBounds(i, &b) && *x >= b.x && *y >= b.y && *x < b.x + b.w && *y < b.y + b.h) return n;
    return 0;
}
static void SetFull(int on) {
    if(on == FullScreen || Bare) return;
    FullScreen = on; SetAt = Ms();
    if(SDL_SetWindowFullscreen(Win, on ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0)) { OsLog("full screen: %s", SDL_GetError()); FullScreen = !on; }
    Left = on ? 0 : Ms();
    Redraw = 1;
}
/* ---- what the interrupt asks of the window ---- */
enum { A_FULL = 1, A_PICTURE = 2, A_CLIPPUT = 4, A_CLIPGET = 8 };
static int Asked, WantFull, WantW, WantH;
static struct { int by, x, y, w, h; } To[64]; static volatile uint32_t ToW, ToR;
static void AskFor(int what) { __atomic_or_fetch(&Asked, what, __ATOMIC_SEQ_CST); Ask(); }
static void PointerAsk(int by, int x, int y, int w, int h) {
    if(!Win || ToW - ToR >= 64) return;
    To[ToW & 63].by = by; To[ToW & 63].x = x; To[ToW & 63].y = y; To[ToW & 63].w = w; To[ToW & 63].h = h;
    __sync_synchronize(); ToW = ToW + 1; Ask();
}
void OsPointerBy(int x, int y, int w, int h) { PointerAsk(1, x, y, w, h); }
void OsPointerTo(int x, int y, int w, int h) { PointerAsk(0, x, y, w, h); }
void OsWindowPicture(int w, int h) { if(Win) { WantW = w; WantH = h; AskFor(A_PICTURE); } }
void OsWindowFull(int on) { if(Win) { WantFull = on; AskFor(A_FULL); } }
int OsWindowIsFull(void) { return FullScreen; }
int OsWindowThere(void) { return Win != NULL; }
int OsWindowActive(void) { return !Win || Active; }
void OsWindowPointer(int show) { if(Win && show != PointerWanted) { PointerWanted = show; Ask(); } }
void OsWindowTitle(const char *t) { if(Win) SDL_SetWindowTitle(Win, t); }       /* (called by OsTitleTick, in this thread) */
void OsWindowMessage(const char *m) { SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "MMBasic", m, NULL); }

/* ---- what is typed and pointed at, for the interrupt ---- */
static OsInput Queue[256]; static volatile uint32_t QHead, QTail;
static void Put(const OsInput *e) {
    if(QHead - QTail >= 255) return;
    Queue[QHead & 255] = *e; __sync_synchronize(); QHead = QHead + 1;
}
int OsInputGet(OsInput *e) {
    if(QTail == QHead) return 0;
    __sync_synchronize(); *e = Queue[QTail & 255]; __sync_synchronize(); QTail = QTail + 1;
    return 1;
}
/* ---- the clipboard's text ---- */
extern volatile int WinPasteTo;                 /* who takes the keys now: PASTE_... in os.h */
static volatile uint32_t Seq = 1, ClipDone; static const char *ClipT, *ClipGot; static int ClipN; static char *Mine, *Kept;
static char *ClipText(int *len) {               /* as MMBasic's characters, or NULL if there is no text */
    char *u = SDL_GetClipboardText(), *o = u ? malloc(strlen(u) + 1) : NULL; int n = 0;
    for(const uint8_t *s = (const uint8_t *)u; o && *s;) {
        uint32_t c = *s++; int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
        if(more) { c &= 0x3F >> more; while(more-- && (*s & 0xC0) == 0x80) c = c << 6 | (*s++ & 63); }
        if(c == 0x2018 || c == 0x2019) c = '\''; else if(c == 0x201C || c == 0x201D) c = '"'; else if(c >= 0x2010 && c <= 0x2015) c = '-'; else if(c == 0xA0) c = ' ';
        if(c == 0xFEFF || c == 0x200B || c == 127 || (c < 32 && c != '\t' && c != '\r' && c != '\n')) continue;
        o[n++] = c < 128 ? (char)c : '?';       /* (a letter MMBasic has not: its place is seen) */
    }
    SDL_free(u);
    if(o) o[n] = 0;
    if(!n) { free(o); o = NULL; }
    *len = n;
    return o;
}
static void CopyText(const char *t, int n) {    /* the editor's text for other programs */
    char *o = malloc((size_t)n * 3 + 1); int k = 0, ok = 1;
    if(!o) return;
    for(int i = 0; i < n && ok;) {              /* is it UTF-8? If not, each byte is a letter of Windows' Western table, as there */
        uint8_t c = t[i++]; int more = c < 0x80 ? 0 : c >= 0xC2 && c < 0xE0 ? 1 : c >= 0xE0 && c < 0xF0 ? 2 : c >= 0xF0 && c < 0xF5 ? 3 : -1;
        if(more < 0 || !c) ok = 0; else while(more--) if(i >= n || (t[i++] & 0xC0) != 0x80) ok = 0;
    }
    if(ok) memcpy(o, t, k = n);
    else for(int i = 0; i < n; i++) { uint8_t c = t[i]; if(!c) continue; if(c < 0x80) o[k++] = c; else if(c < 0xA0) o[k++] = '?'; else o[k++] = 0xC0 | c >> 6, o[k++] = 0x80 | (c & 63); }
    o[k] = 0;
    SDL_SetClipboardText(o); free(Mine); Mine = o; Seq = Seq + 1;
}
static void ClipChanged(void) {                 /* another program's, or our own come back */
    char *u = Mine ? SDL_GetClipboardText() : NULL;
    if(!u || strcmp(u, Mine)) { Seq = Seq + 1; free(Mine); Mine = NULL; }
    SDL_free(u);
}
/* for the interpreter: the clipboard's number (it changes with what is there), text put there (the number then), and the text there, which stays until the next asking */
static int ClipWait(int what) { uint32_t was = ClipDone; AskFor(what); for(int i = 0; i < 30 && ClipDone == was; i++) OsWaitFor(&ClipDone, was, 100); int done = ClipDone != was; __sync_synchronize(); return done; }
uint32_t OsClipSeq(void) { return Win ? Seq : 0; }
uint32_t OsClipPut(const char *t, int n) { if(!Win) return 0; ClipT = t; ClipN = n; ClipWait(A_CLIPPUT); return Seq; }
const char *OsClipGet(int *n) { *n = 0; if(!Win || !ClipWait(A_CLIPGET)) return NULL; *n = ClipN; return ClipGot; }
/* text to be typed */
static char *volatile Paste, *PasteWas; static volatile int PasteAt, PasteKind;
int OsPasteGet(int *kind) {                     /* the next letter, or -1; kind: where it was when the paste began */
    char *p = Paste;
    if(!p) return -1;
    __sync_synchronize(); int c = (uint8_t)p[PasteAt];
    *kind = PasteKind;
    if(!c) { Paste = NULL; return -1; }
    PasteAt = PasteAt + 1;
    return c;
}
int OsPasting(void) { return Paste ? PasteKind : -1; }
void OsPasteStop(void) { Paste = NULL; }
static void PasteText(void) {
    int n, k = WinPasteTo; char *p;
    if(Paste) return;                           /* (one is still being typed) */
    if(k == PASTE_TEXT) { OsInput e = {.kind = OSI_PASTE}; Put(&e); return; }       /* the editor takes it whole */
    if((p = ClipText(&n)) == NULL) return;
    if(k == PASTE_ONE) p[strcspn(p, "\r\n")] = 0;
    free(PasteWas); PasteWas = p; PasteAt = 0; PasteKind = k; __sync_synchronize(); Paste = p;
}
static void CopyPicture(void) {                 /* the picture, in square pixels, for another program to paste */
    int w = Last.w, h = Last.h; uint32_t *d = Pix && w ? malloc((size_t)NatW * NatH * 4) : NULL;
    if(!d) return;
    for(int y = 0; y < NatH; y++) for(int x = 0; x < NatW; x++) d[(size_t)y * NatW + x] = Pix[(size_t)(y * h / NatH) * w + x * w / NatW];
    OsClipPicture(d, NatW, NatH);
    Seq = Seq + 1; free(Mine); Mine = NULL;
}

/* ---- the keyboard: SDL's numbers for the keys are USB's ---- */
static uint8_t Down[6], Mods; static int LocksWere;
static int Locks(void) { SDL_Keymod m = SDL_GetModState(); return ((m & KMOD_NUM) != 0) | ((m & KMOD_CAPS) != 0) << 1 | ((m & KMOD_SCROLL) != 0) << 2; }
static void Report(void) { OsInput e = {.kind = OSI_KEYS, .mods = Mods, .locks = LocksWere = Locks()}; memcpy(e.keys, Down, 6); Put(&e); }
static void Key(int u, int on) {
    if(u >= 0xE0) { uint8_t b = 1 << (u - 0xE0), m = on ? Mods | b : Mods & ~b; if(m == Mods) return; Mods = m; }
    else {
        int i, n = 0; uint8_t k[6] = {0};
        for(i = 0; i < 6; i++) if(Down[i] == u) { if(on) return; } else if(Down[i]) k[n++] = Down[i];
        if(on) { if(n == 6) { memmove(k, k + 1, 5); n = 5; } k[n] = u; }        /* (six at once: the oldest is forgotten) */
        memcpy(Down, k, 6);
    }
    Report();
}
static void AllUp(void) { memset(Down, 0, 6); Mods = 0; Report(); }

/* ---- the mouse. Px, Py: where the program's pointer is in the window, which can be between two of its pixels ---- */
static float Px, Py; static int Inside, Buttons, SeenX = -1, SeenY = -1;        /* (Seen: where SDL's was put from here; its saying so is no move) */
static int ByX, ByY, Sets;                      /* moved by programs so far */
static uint64_t HeldAt, Moved; static int Holds, Held, Idle;    /* a game moves it all the time: it is that program's then, and SDL tells only how far the hand went */
/* The way out of such a game: Ctrl+Alt, both pressed and let go with nothing else, or another window. The mouse is then the desktop's own, and the program sees
   nothing of it, till the picture is clicked. (At rest it is let go too, but the next move would take it again.) */
static int Taken, Free, BothOn; static uint64_t ResetAt;
static void Arrow(void) { static int shown = 1; int a = Free || (PointerWanted && !Held && !Idle); if(a != shown) { shown = a; SDL_ShowCursor(a ? SDL_ENABLE : SDL_DISABLE); } }
static void Warp(void) { SeenX = (int)lroundf(Px); SeenY = (int)lroundf(Py); SDL_WarpMouseInWindow(Win, SeenX, SeenY); }
static void LetGo(void) { Holds = 0; if(Held) { Held = 0; SDL_SetRelativeMouseMode(SDL_FALSE); if(Active) Warp(); Arrow(); } }
const char *OsMouseHint(void) { return Free ? "click the picture to give the mouse back" : Taken ? "Ctrl+Alt frees the mouse" : NULL; }     /* (for the title) */
static void SetFree(int on) {
    if(Free == on || (on && !Taken)) return;
    Free = on; OsLog(on ? "the mouse is free" : "the mouse is the program's again"); LetGo(); Arrow(); OsTitleTick();
    if(on) NoteShow("The mouse is free. Click the picture to give it back."); else NoteHide();
}
static void Took(void) {
    Taken = 1; OsTitleTick();
    if(!Note.last || Ms() - Note.last > 120000) { OsLog("a program holds the mouse"); NoteShow("The program has the mouse. Ctrl+Alt frees it, Ctrl+Alt+R resets MMBasic."); }
    Note.last = Ms();
}
static void NotTaken(void) { if(Taken) { Taken = Free = 0; Note.last = 0; NoteHide(); OsTitleTick(); Arrow(); } }
static void Clip(void) { int w, h; SDL_GetWindowSize(Win, &w, &h); Px = fminf(fmaxf(Px, 0), w - 1); Py = fminf(fmaxf(Py, 0), h - 1); }
static void Mouse(int wheel) {
    Rect r; OsInput e = {.kind = OSI_MOUSE, .bx = ByX, .by = ByY, .sets = Sets, .wheel = wheel, .buttons = Buttons}; Where(&r);
    float x = (Px - r.left) / (r.right - r.left), y = (Py - r.top) / (r.bottom - r.top);
    e.x = x < 0 ? 0 : x > 1 ? 1 : x; e.y = y < 0 ? 0 : y > 1 ? 1 : y;
    Put(&e);
}
static void PointAt(int x, int y, int w, int h) {   /* a program puts it at x, y of its picture */
    Rect r; Where(&r);
    if(!Inside || !Active || w < 1 || h < 1) return;
    Px = r.left + (x + 0.5f) / w * (r.right - r.left); Py = r.top + (y + 0.5f) / h * (r.bottom - r.top);
    if(!Held) Warp();
}
static void PointBy(int x, int y, int w, int h) {   /* or moves it by so much */
    Rect r; Where(&r);
    ByX += x; ByY += y;
    if(!Active || Free || !Inside || w < 1 || h < 1) return;
    Px += x * (r.right - r.left) / w; Py += y * (r.bottom - r.top) / h; Clip();
    HeldAt = Ms();
    if(!Held && ++Holds > 3) { Held = 1; SDL_SetRelativeMouseMode(SDL_TRUE); Arrow(); Took(); }
    if(!Held) Warp();
}
static int Question(const char *q, int warn) {
    const SDL_MessageBoxButtonData b[2] = {{warn ? 0 : SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "OK"}, {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT | (warn ? SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT : 0), 0, "Cancel"}};
    SDL_MessageBoxData d = {SDL_MESSAGEBOX_WARNING | SDL_MESSAGEBOX_BUTTONS_LEFT_TO_RIGHT, Win, "MMBasic", q, 2, b, NULL}; int k = 0;
    LetGo(); AllUp(); OsLog("asked: %s", q);
    if(SDL_ShowMessageBox(&d, &k)) { OsLog("no message box: %s", SDL_GetError()); k = 1; }
    return k == 1;
}
/* Ctrl+Alt+R: the CMM2's reset button. No app or part of MMBasic has these keys (all of their sources searched, 31 December 2026), and the program does not see them */
static void Reset(void) {
    if(OsCloseQuestion() && !Question("The text in the editor has changes that are not saved. Reset MMBasic and lose them?", 1)) return;
    SetFree(1); NoteHide(); OsResetAsk(); ResetAt = Ms();
}
static void Close(void) { const char *q = OsCloseQuestion(); if(!q || Question(q, 1)) OsExit(0); }

static void BestSize(void) {                    /* Ctrl+Alt+Enter: the size MMBasic chooses, after one's own */
    if(Bare) return;
    Sized = 0; PlacedAt = Ms();                 /* (kept, when it has settled) */
    if(FullScreen) { SetFull(0); return; }      /* (it gets that size in a moment) */
    if(SDL_GetWindowFlags(Win) & SDL_WINDOW_MAXIMIZED) { SDL_RestoreWindow(Win); SetAt = Left = Ms(); return; }
    SizeFor(NatW, NatH);
}

/* ---- the events ---- */
static void KeyEvent(const SDL_KeyboardEvent *k) {
    if(OsOptionText("testkeys")) OsLog("key %d %X sym %X mods %X", k->type == SDL_KEYDOWN, k->keysym.scancode, k->keysym.sym, Mods);
    int on = k->type == SDL_KEYDOWN, u = k->keysym.scancode, s = k->keysym.sym, ctrl, shift, alt;
    if(k->repeat || !((u >= 4 && u <= 0x65) || (u >= 0xE0 && u <= 0xE7))) return;         /* (MMBasic has its own repeats) */
    if(on) KeysCheck();
    ctrl = Mods & 0x11; shift = Mods & 0x22; alt = Mods & 0x04;
    if(u == SDL_SCANCODE_F4 && alt) { if(on) Close(); return; }
    if(u == SDL_SCANCODE_RETURN && alt && ctrl && !(Mods & 0x40)) { if(on) { BothOn = 0; BestSize(); } return; }
    if(u == SDL_SCANCODE_RETURN && alt && !(Mods & 0x40)) { if(on) SetFull(!FullScreen); return; }
    if(s == SDLK_r && ctrl && (Mods & 0x44)) { if(on) { AllUp(); BothOn = 0; Reset(); } return; }
    if(on && (s == SDLK_v || s == SDLK_c) && ctrl && shift && !alt) { if(s == SDLK_v) PasteText(); else CopyPicture(); return; }
    /* Ctrl+V and Shift+Insert too where text is typed; the editor has its own Ctrl+V, and a program that reads the keys gets them */
    if(on && !alt && WinPasteTo && WinPasteTo != PASTE_TEXT && s == SDLK_v && ctrl && !shift) { PasteText(); return; }
    if(on && !alt && WinPasteTo && u == SDL_SCANCODE_INSERT && shift && !ctrl) { PasteText(); return; }
    Key(u, on);
    if(u != 0xE0 && u != 0xE4 && u != 0xE2 && u != 0xE6) BothOn = 0;
    else if(on) BothOn = (Mods & 0x11) && (Mods & 0x44) && !(Mods & 0xAA) && !Down[0];
    else if(BothOn) { BothOn = 0; SetFree(1); }
}
static void OddKey(const XKeyEvent *k) {        /* an on-screen keyboard's: X's own event, as SDL knows only the real keys (os_keys.c) */
    static uint8_t was[256]; int mods, u;
    if((k->type != KeyPress && k->type != KeyRelease) || k->keycode > 255) return;
    if(OsOptionText("testkeys")) OsLog("odd key %d %u state %X", k->type == KeyPress, k->keycode, k->state);
    if(k->type == KeyPress) { if((u = KeysOddKey(k->keycode, k->state, &mods)) != 0) { was[k->keycode] = u; Mods = mods; Key(u, 1); } }
    else if((u = was[k->keycode]) != 0) { was[k->keycode] = 0; Key(u, 0); Mods = 0; Report(); }
}
static void WindowEvent(const SDL_WindowEvent *e) {
    switch(e->event) {
    case SDL_WINDOWEVENT_EXPOSED: Redraw = 1; if(!Bordered) { Borders(); if(Bordered && !Sized && !FullScreen) SizeFor(NatW, NatH); } break;
    case SDL_WINDOWEVENT_SIZE_CHANGED: Redraw = 1; if(Note.tex) SDL_DestroyTexture(Note.tex), Note.tex = NULL; break;
    case SDL_WINDOWEVENT_RESIZED: Redraw = 1; if(Ms() - SetAt > 1000 && !FullScreen && !(SDL_GetWindowFlags(Win) & SDL_WINDOW_MAXIMIZED)) { Sized = 1; PlacedAt = Ms(); } break;
    case SDL_WINDOWEVENT_MOVED: if(Ms() - SetAt > 1000) PlacedAt = Ms(); break;
    case SDL_WINDOWEVENT_ENTER: Inside = 1; break;
    case SDL_WINDOWEVENT_LEAVE: if(!Held) Inside = 0; break;
    case SDL_WINDOWEVENT_FOCUS_GAINED: Active = 1; KeysCheck(); Report(); if(Free) NoteShow("Click the picture to give the mouse back to the program."); break;
    case SDL_WINDOWEVENT_FOCUS_LOST: LetGo(); Active = 0; AllUp(); BothOn = 0; if(Taken) SetFree(1); NoteHide(); break;
    case SDL_WINDOWEVENT_CLOSE: Close(); break;
    }
}
static void Event(const SDL_Event *e) {
    static const uint8_t bit[] = {0, 1, 4, 2, 8, 16};       /* SDL: left, middle, right, two more */
    switch(e->type) {
    case SDL_SYSWMEVENT: if(KeysOdd && e->syswm.msg->subsystem == SDL_SYSWM_X11) OddKey(&e->syswm.msg->msg.x11.event.xkey); break;
    case SDL_KEYDOWN: case SDL_KEYUP: if(!KeysOdd) KeyEvent(&e->key); break;
    case SDL_KEYMAPCHANGED: KeysMake(); break;
    case SDL_WINDOWEVENT: WindowEvent(&e->window); break;
    case SDL_MOUSEMOTION:
        Moved = Ms(); if(Idle) { Idle = 0; Arrow(); }
        if(Free) break;
        if(Held) { Px += e->motion.xrel; Py += e->motion.yrel; Clip(); }
        else {
            Inside = 1;
            if(e->motion.x == SeenX && e->motion.y == SeenY) { SeenX = -1; break; }
            SeenX = -1; Px = e->motion.x; Py = e->motion.y;
        }
        Mouse(0); break;
    case SDL_MOUSEBUTTONDOWN:
        BothOn = 0;
        if(e->button.button > 5) break;
        if(!Held && !Free && (e->button.x != (int)lroundf(Px) || e->button.y != (int)lroundf(Py))) Px = e->button.x, Py = e->button.y;
        Inside = 1;
        if(Free) { int x, y, w, h; SetFree(0); Took(); WinMouseIs(&x, &y, &w, &h); PointAt(x, y, w, h); }     /* the pointer goes to where the program has the mouse: the click is no move */
        Buttons |= bit[e->button.button]; Mouse(0); break;
    case SDL_MOUSEBUTTONUP: if(e->button.button <= 5) { Buttons &= ~bit[e->button.button]; if(!Free) Mouse(0); } break;
    case SDL_MOUSEWHEEL: if(!Free && e->wheel.y) Mouse(e->wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -e->wheel.y : e->wheel.y); break;
    case SDL_CLIPBOARDUPDATE: ClipChanged(); break;
    case SDL_QUIT: Close(); break;
    default: OsPadEvent(e);
    }
}
static void DoAsked(void) {
    int a = __atomic_exchange_n(&Asked, 0, __ATOMIC_SEQ_CST);
    if(a & A_PICTURE && (WantW != NatW || WantH != NatH)) {
        NatW = WantW; NatH = WantH; Redraw = 1;
        if(!Sized && !FullScreen && !(SDL_GetWindowFlags(Win) & SDL_WINDOW_MAXIMIZED)) SizeFor(NatW, NatH);
    }
    if(a & A_FULL) SetFull(WantFull);
    while(ToR != ToW) {
        __sync_synchronize(); int i = ToR & 63;
        if(To[i].by) PointBy(To[i].x, To[i].y, To[i].w, To[i].h); else { Sets++; if(!Free) PointAt(To[i].x, To[i].y, To[i].w, To[i].h); }
        __sync_synchronize(); ToR = ToR + 1;
    }
    if(a & A_CLIPPUT) { CopyText(ClipT, ClipN); OsWake(&ClipDone); }
    if(a & A_CLIPGET) { free(Kept); ClipGot = Kept = ClipText(&ClipN); OsWake(&ClipDone); }
    Arrow();
}
volatile int OsKeepAwake;
static void EachSecond(void) {
    static int awake;
    if(ResetAt && !OsResetWaits()) ResetAt = 0;
    if(ResetAt && Ms() - ResetAt > 5000) { ResetAt = 0; if(Question("MMBasic does not answer. Close it?", 0)) OsExit(0); }
    if(WinPasteTo) NotTaken();
    if(*Note.t && Ms() - Note.at > 5000) NoteHide();
    OsTitleTick();
    if(Holds && Ms() - HeldAt > 1000) LetGo();
    if(FullScreen && !Idle && Ms() - Moved > 3000) { Idle = 1; Arrow(); }
    if(PlacedAt && Ms() - PlacedAt > 1000) PlaceKeep();
    if(awake != OsKeepAwake) { awake = OsKeepAwake; if(awake) SDL_DisableScreenSaver(); else SDL_EnableScreenSaver(); }
}
void OsWindowOpen(void) {                       /* in the first thread, before MMBasic starts */
    static const char *const h[][2] = {{SDL_HINT_NO_SIGNAL_HANDLERS, "1"}, {SDL_HINT_VIDEO_X11_NET_WM_BYPASS_COMPOSITOR, "0"}, {SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0"}, {SDL_HINT_APP_NAME, "MMBasic"},
        {SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1"}, {SDL_HINT_MOUSE_RELATIVE_SYSTEM_SCALE, "1"}, {SDL_HINT_TOUCH_MOUSE_EVENTS, "1"}, {SDL_HINT_IME_SHOW_UI, "0"}};
    int x, y, w = 800, ht = 600, kept; uint32_t n;
    for(unsigned i = 0; i < sizeof(h) / sizeof(h[0]); i++) SDL_SetHint(h[i][0], h[i][1]);
    setenv("SDL_VIDEO_X11_WMCLASS", "MMBasic", 0); setenv("SDL_VIDEO_WAYLAND_WMCLASS", "MMBasic", 0);
    if(getenv("DISPLAY") && !getenv("SDL_VIDEODRIVER")) SDL_SetHint(SDL_HINT_VIDEODRIVER, "x11,wayland");      /* (a Wayland window cannot say where it wants to be, so a larger MODE would go off the screen) */
    if(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) { OsLog("no window: %s", SDL_GetError()); return; }
    const char *drv = SDL_GetCurrentVideoDriver(); OsLog("the window is by SDL %d.%d.%d, %s", SDL_MAJOR_VERSION, SDL_MINOR_VERSION, SDL_PATCHLEVEL, drv);
    Bare = !strcasecmp(drv, "kmsdrm") || !strcasecmp(drv, "rpi");
    SDL_EventState(SDL_SYSWMEVENT, SDL_ENABLE); AskEvent = SDL_RegisterEvents(1); OsXOpen();
    if((kept = PlaceAsKept(&x, &y, &w, &ht)) == 4 && w > 100 && ht > 100) Sized = 1; else w = 800, ht = 600;
    SDL_Window *win = SDL_CreateWindow("MMBasic", kept ? x - w / 2 : SDL_WINDOWPOS_CENTERED, kept ? y - ht / 2 : SDL_WINDOWPOS_CENTERED, w, ht, SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE | (Bare ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
    if(!win) { OsLog("no window: %s", SDL_GetError()); SDL_QuitSubSystem(SDL_INIT_VIDEO); return; }
    Win = win; FullScreen = Bare;
    SDL_SetWindowMinimumSize(Win, 240, 180); SDL_StopTextInput(); SDL_EnableScreenSaver();
    const uint8_t *ico = OsResource(1, &n);     /* 64 x 64 pixels (build_linux.py) */
    if(ico) { SDL_Surface *s = SDL_CreateRGBSurfaceWithFormatFrom((void *)ico, 64, 64, 32, 256, SDL_PIXELFORMAT_ARGB8888); if(s) SDL_SetWindowIcon(Win, s), SDL_FreeSurface(s); }
    if(!Sized) SizeFor(NatW, NatH);
    CardOpen(); KeysMake(); OsPadOpen();
    OsThread(Helper, NULL);
    SDL_ShowWindow(Win);
    if(!OsOptionText("background")) SDL_RaiseWindow(Win);
}
void OsWindowRun(void) {
    uint64_t second = Ms(); SDL_Event e; int wait = 20;
    for(;;) {
        if(SDL_WaitEventTimeout(&e, wait)) do { if(e.type == AskEvent) Pushed = 0; else Event(&e); } while(SDL_PollEvent(&e));
        DoAsked();
        if(Locks() != LocksWere && Active) Report();
        if(Left && Ms() - Left > 300) { Left = 0; if(!Sized && !FullScreen && !(SDL_GetWindowFlags(Win) & SDL_WINDOW_MAXIMIZED)) SizeFor(NatW, NatH); }
        if(Ms() - second >= 1000) { second = Ms(); EachSecond(); }
        if(FrameNew || Redraw || Card) DrawIt();
        wait = OsPadTick(); if(Left && wait > 50) wait = 50;
    }
}
