/* A picture on the clipboard, as a PNG: SDL has text only there. X's way: a window of our own says that it has it, and gives it to who asks, till another program has
   something. (Under Wayland, X's clipboard is the desktop's too: SDL's window is one of X's there) */
#include <SDL.h>
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <dlfcn.h>
#include <stdlib.h>
#include <string.h>
#include "os.h"
#include "lin.h"
#include "keys.h"
typedef struct { uint8_t *b; size_t n; } Png;
static uint32_t Crc(uint32_t c, const uint8_t *p, size_t n) {
    static uint32_t t[256];
    if(!t[1]) for(uint32_t i = 0; i < 256; i++) { uint32_t x = i; for(int k = 0; k < 8; k++) x = x & 1 ? 0xEDB88320u ^ x >> 1 : x >> 1; t[i] = x; }
    while(n--) c = t[(c ^ *p++) & 255] ^ c >> 8;
    return c;
}
static uint8_t *Be(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; return p + 4; }
static uint8_t *Chunk(uint8_t *p, const char *t, uint32_t n) { Be(p, n); memcpy(p + 4, t, 4); return Be(p + 8 + n, ~Crc(~0u, p + 4, n + 4)); }      /* (its n bytes are there) */
static Png Encode(const uint32_t *px, int w, int h) {       /* not made smaller */
    size_t row = (size_t)w * 3 + 1, all = row * h, k = 0; uint8_t *b = malloc(all + all / 65000 * 5 + 200), *p = b, *q, *raw = malloc(all); uint32_t a = 1, s = 0; Png r = {0};
    if(!b || !raw) { free(b); free(raw); return r; }
    q = raw; for(int y = 0; y < h; y++) { *q++ = 0; for(int x = 0; x < w; x++) { uint32_t c = *px++; *q++ = c >> 16; *q++ = c >> 8; *q++ = c; } }
    memcpy(p, "\x89PNG\r\n\x1a\n", 8); p += 8;
    Be(Be(p + 8, w), h); memcpy(p + 16, "\x08\x02\0\0\0", 5); p = Chunk(p, "IHDR", 13);
    q = p + 8; *q++ = 0x78; *q++ = 1;
    while(k < all) { uint32_t n = all - k > 65000 ? 65000 : all - k; *q++ = k + n == all; *q++ = n; *q++ = n >> 8; *q++ = ~n; *q++ = ~n >> 8; memcpy(q, raw + k, n); q += n; k += n; }
    for(size_t i = 0; i < all; i++) { a = (a + raw[i]) % 65521; s = (s + a) % 65521; }
    q = Be(q, s << 16 | a);
    p = Chunk(p, "IDAT", (uint32_t)(q - p - 8)); p = Chunk(p, "IEND", 0);
    free(raw); r.b = b; r.n = p - b;
    return r;
}
#define F(name) static __typeof__(X##name) *p##name;
#define ALL F(SetErrorHandler) F(OpenDisplay) F(CloseDisplay) F(CreateSimpleWindow) F(InternAtom) F(SetSelectionOwner) F(GetSelectionOwner) F(NextEvent) F(ChangeProperty) F(SendEvent) F(Flush) F(DefaultRootWindow)
ALL
#undef F
static void *Lib;
static int Wrong(Display *d, XErrorEvent *e) { (void)d; OsLog("X: error %d, request %d", e->error_code, e->request_code); return 0; }
void OsXOpen(void) {                            /* X ends a program at its first mistake, also when another program's window has gone before it had its answer: not this one */
    const char *drv = SDL_GetCurrentVideoDriver();
    if(!drv || strcmp(drv, "x11") || (Lib = dlopen("libX11.so.6", RTLD_NOW)) == NULL) return;
#define F(name) if((p##name = (__typeof__(p##name))dlsym(Lib, "X" #name)) == NULL) { Lib = NULL; return; }
    ALL
#undef F
    pSetErrorHandler(Wrong);
}
static void *Serve(void *arg) {                 /* till another program has the clipboard */
    Png g = *(Png *)arg; free(arg);
    Display *d = pOpenDisplay(NULL); XEvent e;
    if(d) {
        Window w = pCreateSimpleWindow(d, pDefaultRootWindow(d), 0, 0, 1, 1, 0, 0, 0); Atom clip = pInternAtom(d, "CLIPBOARD", False), png = pInternAtom(d, "image/png", False), targets = pInternAtom(d, "TARGETS", False);
        pSetSelectionOwner(d, clip, w, CurrentTime);
        while(pGetSelectionOwner(d, clip) == w) {
            pNextEvent(d, &e);
            if(e.type == SelectionClear) break;
            if(e.type != SelectionRequest) continue;
            XSelectionRequestEvent *q = &e.xselectionrequest; XEvent a = {0}; Atom has[2] = {targets, png}, to = q->property ? q->property : q->target;
            a.xselection.type = SelectionNotify; a.xselection.requestor = q->requestor; a.xselection.selection = q->selection; a.xselection.target = q->target; a.xselection.time = q->time;
            if(q->target == targets) pChangeProperty(d, q->requestor, to, XA_ATOM, 32, PropModeReplace, (unsigned char *)has, 2), a.xselection.property = to;
            else if(q->target == png) pChangeProperty(d, q->requestor, to, png, 8, PropModeReplace, g.b, (int)g.n), a.xselection.property = to;
            pSendEvent(d, q->requestor, False, 0, &a); pFlush(d);
        }
        pCloseDisplay(d);
    }
    free(g.b);
    return NULL;
}
void OsClipPicture(uint32_t *px, int w, int h) {
    Png *g = malloc(sizeof(Png));
    if(g) *g = Encode(px, w, h);
    free(px);
    if(!g || !g->b || !Lib) { OsLog("the picture cannot be copied here"); if(g) free(g->b); free(g); return; }
    OsLog("picture copied: %d x %d", w, h);
    OsThread(Serve, g);
}
