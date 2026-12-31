/* The window: the picture drawn with Direct2D, the keyboard, the mouse, the clipboard, full screen. Three threads touch
   it: the program's first thread has the window and its messages, one draws, and the interrupt thread hands over each
   frame (OsFrameBegin, OsFrameEnd) and takes what was typed (OsInputGet). */
#define UNICODE
#define _UNICODE
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <d2d1.h>
#include <dwmapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
extern "C" {
#include "os.h"
}

static HWND Wnd; static HANDLE FrameEvent; static CRITICAL_SECTION FrameLock;
static volatile int FullScreen, Closing, PointerWanted = 1, Background;
static int NatW = 800, NatH = 600; static bool Sized;           /* the picture in square pixels; sized by hand */

/* ---- frames ---- */
static OsFrame Next; static uint8_t *Raw, *Old; static uint32_t RawSize, OldSize; static OsFrame Last;
static uint32_t *Pix; static uint32_t PixSize; static volatile LONG Redraw = 1;
int OsFrameBegin(OsFrame *f, uint32_t bytes) {   /* 1: copy bytes to f->raw, then OsFrameEnd; 0: the last is still being made */
    if(!Wnd || !TryEnterCriticalSection(&FrameLock)) return 0;
    if(bytes > RawSize) { VirtualFree(Raw, 0, MEM_RELEASE); Raw = (uint8_t *)VirtualAlloc(NULL, bytes, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); RawSize = Raw ? bytes : 0; }
    if(!Raw) { LeaveCriticalSection(&FrameLock); return 0; }
    f->raw = Raw; f->bytes = bytes;
    return 1;
}
void OsFrameEnd(const OsFrame *f) { Next = *f; LeaveCriticalSection(&FrameLock); SetEvent(FrameEvent); }

static inline uint32_t Px565(uint32_t p) { uint32_t r = p >> 11 & 31, g = p >> 5 & 63, b = p & 31; return (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2); }
static inline uint32_t Over4444(uint32_t back, uint32_t p) {
    uint32_t a = p >> 12;
    if(a == 15) return (p >> 8 & 15) * 0x110000 | (p >> 4 & 15) * 0x1100 | (p & 15) * 0x11;
    if(!a) return back;
    uint32_t o = 0;
    for(int s = 16, q = 8; s >= 0; s -= 8, q -= 4) o |= (((p >> q & 15) * 17 * a + (back >> s & 255) * (15 - a)) / 15) << s;
    return o;
}
static bool Convert(int *w, int *h) {           /* the frame as 32-bit pixels; false: as it was */
    static uint32_t t565[65536]; static bool made;
    if(!made) { for(int i = 0; i < 65536; i++) t565[i] = Px565(i); made = true; }
    EnterCriticalSection(&FrameLock);
    OsFrame f = Next; bool ok = f.raw && f.w > 0 && f.h > 0;
    if(ok) {
        ok = f.w != Last.w || f.h != Last.h || f.kind != Last.kind || f.bytes != Last.bytes || f.back != Last.back || memcmp(f.clut, Last.clut, sizeof(f.clut)) || OldSize < f.bytes || memcmp(Old, f.raw, f.bytes);
        if(ok) {
            uint8_t *t = Raw; uint32_t n = RawSize;     /* the two buffers change places: the next is copied over the old one */
            Raw = Old; RawSize = OldSize; Old = t; OldSize = n;
            Next.raw = NULL; Last = f; Last.raw = Old;
        }
    }
    LeaveCriticalSection(&FrameLock);
    *w = Last.w; *h = Last.h;
    if(!ok) return false;
    uint32_t n = (uint32_t)Last.w * Last.h;
    if(n > PixSize) { free(Pix); Pix = (uint32_t *)malloc(n * 4); PixSize = n; }
    const uint8_t *p = Old; uint32_t *d = Pix;
    if(Last.kind == OSK_L8) for(uint32_t i = 0; i < n; i++) d[i] = Last.clut[p[i]];
    else if(Last.kind == OSK_565) { const uint16_t *q = (const uint16_t *)p; for(uint32_t i = 0; i < n; i++) d[i] = t565[q[i]]; }
    else if(Last.kind == OSK_4444X2) {
        const uint16_t *a = (const uint16_t *)p, *b = a + n; uint32_t back = Last.back & 0xFFFFFF;
        for(uint32_t i = 0; i < n; i++) d[i] = Over4444(Over4444(back, a[i]), b[i]);
    } else memcpy(d, p, n * 4);
    return true;
}

/* where the picture is in the window: as large as fits, its shape kept */
static void Place(int cw, int ch, D2D1_RECT_F *r) {
    double s = fmin((double)cw / NatW, (double)ch / NatH);
    if(s >= 1 && s - floor(s) < 0.02) s = floor(s);
    double w = floor(NatW * s + 0.5), h = floor(NatH * s + 0.5), x = floor((cw - w) / 2), y = floor((ch - h) / 2);
    *r = D2D1::RectF((float)x, (float)y, (float)(x + w), (float)(y + h));
}
static DWORD WINAPI Draw(void *) {
    ID2D1Factory *fac = NULL; ID2D1HwndRenderTarget *rt = NULL; ID2D1Bitmap *bm = NULL; ID2D1BitmapRenderTarget *big = NULL;
    int bw = 0, bh = 0, bigk = 0; UINT rw = 0, rh = 0; DWORD last = 0;
    if(FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory), NULL, (void **)&fac))) OsFatal("Direct2D, which is part of Windows, would not start.");
    while(!Closing) {
        WaitForSingleObject(FrameEvent, 50);
        int w, h; bool changed = Convert(&w, &h);
        RECT c; GetClientRect(Wnd, &c);
        if(c.right < 1 || c.bottom < 1 || !w || !h) continue;
        bool again = InterlockedExchange(&Redraw, 0) != 0 || (UINT)c.right != rw || (UINT)c.bottom != rh || GetTickCount() - last > 1000;
        if(!changed && !again) continue;
        last = GetTickCount();
        if(!rt) {
            D2D1_RENDER_TARGET_PROPERTIES p = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), 96, 96);
            if(FAILED(fac->CreateHwndRenderTarget(p, D2D1::HwndRenderTargetProperties(Wnd, D2D1::SizeU(c.right, c.bottom), D2D1_PRESENT_OPTIONS_IMMEDIATELY), &rt))) { Sleep(200); continue; }
            rw = c.right; rh = c.bottom; bw = 0; changed = true;
        }
        if((UINT)c.right != rw || (UINT)c.bottom != rh) { rt->Resize(D2D1::SizeU(c.right, c.bottom)); rw = c.right; rh = c.bottom; }
        if(bw != w || bh != h || !bm) {
            if(bm) bm->Release();
            bm = NULL;
            if(big) { big->Release(); big = NULL; }
            if(FAILED(rt->CreateBitmap(D2D1::SizeU(w, h), NULL, 0, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), 96, 96), &bm))) { Sleep(200); continue; }
            bw = w; bh = h; changed = true;
        }
        if(changed) bm->CopyFromMemory(NULL, Pix, w * 4);
        D2D1_RECT_F r; Place(rw, rh, &r);
        float sx = (r.right - r.left) / w, sy = (r.bottom - r.top) / h;
        bool whole = sx == floorf(sx) && sy == floorf(sy);
        ID2D1Bitmap *from = bm;
        if(!whole && sx > 1 && sy > 1) {        /* sharp at any size: each pixel made a whole number larger, then the rest smoothly */
            int k = (int)ceilf(fmaxf(sx, sy)); if(k > 4) k = 4;
            if(!big || bigk != k) {
                if(big) big->Release();
                big = NULL; bigk = k;
                D2D1_SIZE_F sz = D2D1::SizeF((float)w * k, (float)h * k);
                rt->CreateCompatibleRenderTarget(&sz, NULL, NULL, D2D1_COMPATIBLE_RENDER_TARGET_OPTIONS_NONE, &big);
            }
            if(big) {
                big->BeginDraw();
                big->DrawBitmap(bm, D2D1::RectF(0, 0, (float)w * k, (float)h * k), 1, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
                if(SUCCEEDED(big->EndDraw())) big->GetBitmap(&from);
            }
        }
        rt->BeginDraw();
        rt->Clear(D2D1::ColorF(0, 0, 0));
        rt->DrawBitmap(from, r, 1, whole ? D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR : D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        HRESULT e = rt->EndDraw();
        if(from != bm) from->Release();
        if(FAILED(e)) {                         /* the graphics card went away (a new driver, a remote desktop): all again */
            if(big) { big->Release(); big = NULL; }
            if(bm) { bm->Release(); bm = NULL; }
            rt->Release(); rt = NULL;
        }
    }
    return 0;
}

/* ---- the window's size ---- */
static int Limit(int x, int lo, int hi) { if(x > hi) x = hi; return x < lo ? lo : x; }
static void SizeFor(int natw, int nath) {       /* the largest whole number of times at which the window, its title and the taskbar all show; else made just small enough */
    MONITORINFO m = {sizeof(m)};
    GetMonitorInfoW(MonitorFromWindow(Wnd, MONITOR_DEFAULTTONEAREST), &m);
    RECT f = {0, 0, 0, 0};
    int dpi = GetDpiForWindow(Wnd), tw, th; const char *t = OsOptionText("monitor");        /* -monitor 1280x720: sized as for that one, for tests */
    if(t && sscanf(t, "%dx%d", &tw, &th) == 2) { m.rcWork = {0, 0, tw, th - 48}; dpi = 96; }
    AdjustWindowRectExForDpi(&f, WS_OVERLAPPEDWINDOW, FALSE, 0, dpi);
    int ew = f.right - f.left, eh = f.bottom - f.top, aw = m.rcWork.right - m.rcWork.left - ew, ah = m.rcWork.bottom - m.rcWork.top - eh;
    int k = (int)fmin((double)aw / natw, (double)ah / nath), w, h;
    if(k >= 1) w = natw * k, h = nath * k;
    else { double s = fmin(1.0, fmin((double)aw / natw, (double)ah / nath)); w = (int)(natw * s); h = (int)(nath * s); }
    RECT o; GetWindowRect(Wnd, &o);
    int x = (o.left + o.right - w - ew) / 2, y = (o.top + o.bottom - h - eh) / 2;
    x = Limit(x, m.rcWork.left, m.rcWork.right - w - ew); y = Limit(y, m.rcWork.top, m.rcWork.bottom - h - eh);
    OsLog("picture %d x %d, window %d x %d inside, %d x %d outside", natw, nath, w, h, w + ew, h + eh);
    SetWindowPos(Wnd, NULL, x, y, w + ew, h + eh, SWP_NOZORDER | SWP_NOACTIVATE);
}
/* where it is put is kept: its middle, and its size if that was chosen too */
static RECT Entered;
static void PlaceKeep(void) {
    char t[80]; RECT o;
    if((Background && !OsOptionText("testplace")) || FullScreen || IsZoomed(Wnd) || IsIconic(Wnd)) return;
    GetWindowRect(Wnd, &o);
    int n = sprintf(t, "%d,%d", (int)(o.left + o.right) / 2, (int)(o.top + o.bottom) / 2);
    if(Sized) sprintf(t + n, ",%d,%d", (int)(o.right - o.left), (int)(o.bottom - o.top));
    WinSettingTextPut("window", t);
}
static void PlaceAsKept(void) {
    int x, y, w, h, n = sscanf(WinSettingText("window"), "%d,%d,%d,%d", &x, &y, &w, &h); RECT o; POINT p = {x, y};
    if((Background && !OsOptionText("testplace")) || n < 2 || !MonitorFromPoint(p, MONITOR_DEFAULTTONULL)) return;
    GetWindowRect(Wnd, &o);
    if(n == 4 && w > 100 && h > 100) Sized = true; else w = o.right - o.left, h = o.bottom - o.top;
    SetWindowPos(Wnd, NULL, x - w / 2, y - h / 2, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
}
static WINDOWPLACEMENT Before = {sizeof(Before)};
static void SetFull(int on) {
    if(on == FullScreen) return;
    if(on) {
        MONITORINFO m = {sizeof(m)};
        GetWindowPlacement(Wnd, &Before);
        GetMonitorInfoW(MonitorFromWindow(Wnd, MONITOR_DEFAULTTONEAREST), &m);
        FullScreen = 1;
        SetWindowLongW(Wnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
        SetWindowPos(Wnd, HWND_TOP, m.rcMonitor.left, m.rcMonitor.top, m.rcMonitor.right - m.rcMonitor.left, m.rcMonitor.bottom - m.rcMonitor.top, SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
    } else {
        FullScreen = 0;
        SetWindowLongW(Wnd, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
        SetWindowPlacement(Wnd, &Before);
        SetWindowPos(Wnd, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    }
}
#define WM_NATURAL (WM_APP + 1)
#define WM_FULL (WM_APP + 2)
#define WM_TITLE (WM_APP + 3)
#define WM_POINTER (WM_APP + 4)
#define WM_COPYTEXT (WM_APP + 5)
#define WM_GIVETEXT (WM_APP + 6)
void OsWindowPicture(int w, int h) { if(Wnd) PostMessageW(Wnd, WM_NATURAL, w, h); }
void OsWindowFull(int on) { if(Wnd) PostMessageW(Wnd, WM_FULL, on, 0); }
int OsWindowIsFull(void) { return FullScreen; }
int OsWindowThere(void) { return Wnd != NULL; }
#define WM_POINTAT (WM_APP + 20)
#define WM_POINTBY (WM_APP + 21)
void OsPointerBy(int x, int y, int w, int h) { if(Wnd) PostMessageW(Wnd, WM_POINTBY, MAKEWPARAM(w, h), MAKELPARAM(x, y)); }
void OsPointerTo(int x, int y, int w, int h) { if(Wnd) PostMessageW(Wnd, WM_POINTAT, MAKEWPARAM(w, h), MAKELPARAM(x, y)); }
int OsWindowActive(void) { return !Wnd || GetForegroundWindow() == Wnd; }
void OsWindowPointer(int show) { if(Wnd && show != PointerWanted) { PointerWanted = show; PostMessageW(Wnd, WM_POINTER, 0, 0); } }
void OsWindowTitle(const char *utf8) {
    static WCHAR t[300];
    if(!Wnd) return;
    MultiByteToWideChar(CP_UTF8, 0, utf8, -1, t, 299);
    PostMessageW(Wnd, WM_TITLE, 0, (LPARAM)t);
}

/* ---- what is typed and pointed at, for the interrupt thread ---- */
static OsInput Queue[256]; static volatile LONG QHead, QTail;
static void Put(const OsInput *e) {
    LONG h = QHead, n = (h + 1) & 255;
    if(n == QTail) return;
    Queue[h] = *e; MemoryBarrier(); QHead = n;
}
int OsInputGet(OsInput *e) {
    LONG t = QTail;
    if(t == QHead) return 0;
    *e = Queue[t]; MemoryBarrier(); QTail = (t + 1) & 255;
    return 1;
}
/* ---- the clipboard's text. Everything is done in the window's thread: the interpreter asks it with a message, and the
   interrupt thread, which may stop the interpreter in the middle of anything, only takes letters and never frees memory ---- */
extern "C" volatile int WinPasteTo;             /* who takes the keys now: PASTE_... in os.h */
/* A test (-background) on the user's own desktop leaves his clipboard alone, both ways: it is as if there were none.
   test/paste.py tests it in a window station of its own */
static bool ClipThere(void) {
    static int there = -1;
    if(there < 0) { WCHAR n[80] = L""; GetUserObjectInformationW(GetProcessWindowStation(), UOI_NAME, n, sizeof(n), NULL); there = !Background || lstrcmpiW(n, L"WinSta0"); }
    return there;
}
static uint32_t ClipSeq(void) { return ClipThere() ? GetClipboardSequenceNumber() : 0; }
static bool ClipOpen(void) {                    /* (another program may have it for a moment) */
    if(!ClipThere()) return false;
    for(int i = 0; i < 20; i++) { if(OpenClipboard(Wnd)) return true; Sleep(10); }
    return false;
}
static char *ClipText(int *len) {               /* as MMBasic's characters, or NULL if there is no text */
    char *o = NULL; int n = 0;
    if(!ClipOpen()) return NULL;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    const WCHAR *s = h ? (const WCHAR *)GlobalLock(h) : NULL;
    if(s && (o = (char *)malloc(wcslen(s) + 1)) != NULL) {
        for(; *s; s++) {
            WCHAR c = *s;
            if(c == 0x2018 || c == 0x2019) c = '\''; else if(c == 0x201C || c == 0x201D) c = '"'; else if(c >= 0x2010 && c <= 0x2015) c = '-'; else if(c == 0xA0) c = ' ';
            if(c == 0xFEFF || c == 0x200B || (c >= 0xDC00 && c <= 0xDFFF) || c == 127 || (c < 32 && c != '\t' && c != '\r' && c != '\n')) continue;
            o[n++] = c < 128 ? (char)c : '?';   /* (a letter MMBasic has not: its place is seen) */
        }
        o[n] = 0;
    }
    if(s) GlobalUnlock(h);
    CloseClipboard();
    if(o && !n) { free(o); o = NULL; }
    *len = n;
    return o;
}
/* text to be typed */
static char *volatile Paste, *PasteWas; static volatile int PasteAt, PasteKind;
int OsPasteGet(int *kind) {                     /* the next letter, or -1; kind: where it was when the paste began */
    char *p = Paste;
    if(!p) return -1;
    int c = (uint8_t)p[PasteAt];
    *kind = PasteKind;
    if(!c) { Paste = NULL; return -1; }
    PasteAt++;
    return c;
}
int OsPasting(void) { return Paste ? PasteKind : -1; }
void OsPasteStop(void) { Paste = NULL; }
static void PasteText(void) {
    int n, k = WinPasteTo; char *p;
    if(Paste) return;                           /* (one is still being typed) */
    if(k == PASTE_TEXT) { OsInput e; memset(&e, 0, sizeof(e)); e.kind = OSI_PASTE; Put(&e); return; }     /* the editor takes it whole */
    if((p = ClipText(&n)) == NULL) return;
    if(k == PASTE_ONE) p[strcspn(p, "\r\n")] = 0;
    free(PasteWas); PasteWas = p; PasteAt = 0; PasteKind = k; MemoryBarrier(); Paste = p;
}
static bool ClipPut(UINT kind, const void *d, size_t n) {
    HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, n);
    if(!g) return false;
    memcpy(GlobalLock(g), d, n); GlobalUnlock(g);
    return SetClipboardData(kind, g) != NULL;
}
static void CopyPicture(void) {                 /* the picture, in square pixels, for another program to paste */
    EnterCriticalSection(&FrameLock);
    int w = Last.w, h = Last.h, W = NatW, H = NatH; size_t n = sizeof(BITMAPINFOHEADER) + (size_t)W * H * 4;
    uint8_t *b = (uint8_t *)malloc(n);
    if(b && Pix && w) {
        BITMAPINFOHEADER *i = (BITMAPINFOHEADER *)b;
        memset(i, 0, sizeof(*i)); i->biSize = sizeof(*i); i->biWidth = W; i->biHeight = H; i->biPlanes = 1; i->biBitCount = 32; i->biSizeImage = W * H * 4;
        uint32_t *d = (uint32_t *)(i + 1);
        for(int y = 0; y < H; y++) for(int x = 0; x < W; x++) d[(size_t)(H - 1 - y) * W + x] = Pix[(size_t)(y * h / H) * w + x * w / W];
        if(ClipOpen()) { EmptyClipboard(); ClipPut(CF_DIB, b, n); CloseClipboard(); }
    }
    free(b);
    LeaveCriticalSection(&FrameLock);
}
typedef struct { const char *t; int n; } ClipArg;
static LRESULT CopyText(ClipArg *a) {           /* the editor's text for other programs, with Windows' line ends */
    int cp = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, a->t, a->n, NULL, 0) ? CP_UTF8 : 1252;
    int n = MultiByteToWideChar(cp, 0, a->t, a->n, NULL, 0), k = 0;
    WCHAR *t = (WCHAR *)malloc((n + 1) * 2), *o = (WCHAR *)malloc((n + 1) * 4);
    if(t && o) {
        MultiByteToWideChar(cp, 0, a->t, a->n, t, n);
        for(int i = 0; i < n; i++) { if(t[i] == '\n' && (!i || t[i - 1] != '\r')) o[k++] = '\r'; o[k++] = t[i]; }
        o[k++] = 0;
        if(ClipOpen()) { EmptyClipboard(); ClipPut(CF_UNICODETEXT, o, k * 2); CloseClipboard(); }
    }
    free(t); free(o);
    return ClipSeq();
}
/* for the interpreter: the clipboard's number (it changes with what is there), text put there (the number then), and the
   text there, which stays until the next asking */
uint32_t OsClipSeq(void) { return ClipSeq(); }
uint32_t OsClipPut(const char *t, int n) { ClipArg a = {t, n}; return Wnd ? (uint32_t)SendMessageW(Wnd, WM_COPYTEXT, 0, (LPARAM)&a) : 0; }
const char *OsClipGet(int *n) { *n = 0; return Wnd ? (const char *)SendMessageW(Wnd, WM_GIVETEXT, 0, (LPARAM)n) : NULL; }

/* Windows' scan codes to the USB keyboard's numbers; [1] with the extended bit */
static const uint8_t Usage[2][128] = {{
    0, 0x29, 0x1E, 0x1F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x2D, 0x2E, 0x2A, 0x2B,
    0x14, 0x1A, 0x08, 0x15, 0x17, 0x1C, 0x18, 0x0C, 0x12, 0x13, 0x2F, 0x30, 0x28, 0xE0, 0x04, 0x16,
    0x07, 0x09, 0x0A, 0x0B, 0x0D, 0x0E, 0x0F, 0x33, 0x34, 0x35, 0xE1, 0x31, 0x1D, 0x1B, 0x06, 0x19,
    0x05, 0x11, 0x10, 0x36, 0x37, 0x38, 0xE5, 0x55, 0xE2, 0x2C, 0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0x3E,
    0x3F, 0x40, 0x41, 0x42, 0x43, 0x48, 0x47, 0x5F, 0x60, 0x61, 0x56, 0x5C, 0x5D, 0x5E, 0x57, 0x59,
    0x5A, 0x5B, 0x62, 0x63, 0x46, 0, 0x64, 0x44, 0x45}, {0}};
static uint8_t Usage1(int s) {
    switch(s) {
    case 0x1C: return 0x58; case 0x1D: return 0xE4; case 0x35: return 0x54; case 0x37: return 0x46; case 0x38: return 0xE6;
    case 0x45: return 0x53; case 0x46: return 0x48; case 0x47: return 0x4A; case 0x48: return 0x52; case 0x49: return 0x4B;
    case 0x4B: return 0x50; case 0x4D: return 0x4F; case 0x4F: return 0x4D; case 0x50: return 0x51; case 0x51: return 0x4E;
    case 0x52: return 0x49; case 0x53: return 0x4C; case 0x5B: return 0xE3; case 0x5C: return 0xE7; case 0x5D: return 0x65;
    }
    return 0;
}
static uint8_t Down[6], Mods; static uint16_t ScanOf[256];
static void Report(void) {
    OsInput e; memset(&e, 0, sizeof(e));
    e.kind = OSI_KEYS; e.mods = Mods; memcpy(e.keys, Down, 6);
    e.locks = (GetKeyState(VK_NUMLOCK) & 1) | (GetKeyState(VK_CAPITAL) & 1) << 1 | (GetKeyState(VK_SCROLL) & 1) << 2;
    Put(&e);
}
static void Key(int scan, int ext, bool on) {
    uint8_t u = scan < 128 ? ext ? Usage1(scan) : Usage[0][scan] : 0;
    if(!u) return;
    ScanOf[u] = scan | (ext ? 0xE000 : 0);
    if(u >= 0xE0) { uint8_t b = 1 << (u - 0xE0), m = on ? Mods | b : Mods & ~b; if(m == Mods) return; Mods = m; }
    else {
        int i, n = 0; uint8_t k[6] = {0};
        for(i = 0; i < 6; i++) if(Down[i] == u) { if(on) return; } else if(Down[i]) k[n++] = Down[i];
        if(on) { if(n == 6) { memmove(k, k + 1, 5); n = 5; } k[n] = u; }    /* (six at once: the oldest is forgotten) */
        memcpy(Down, k, 6);
    }
    Report();
}
static void AllUp(void) { memset(Down, 0, 6); Mods = 0; Report(); }

/* the letter a key gives with Windows' own layout: Unicode; 0 none; -1 not a key with a letter; -2 an accent that waits.
   Called in the interrupt thread, so nothing of the window's is asked for */
static volatile HKL Layout;
static int Letter(int usage, int mods, int locks, WCHAR *o, bool keep) {
    BYTE s[256] = {0}; int scan = ScanOf[usage & 255] & 255; bool ext = ScanOf[usage & 255] & 0xE000;
    HKL l = Layout;
    if(!scan || ext) return -1;
    UINT vk = MapVirtualKeyExW(scan, MAPVK_VSC_TO_VK_EX, l);
    if(mods & 0x22) s[VK_SHIFT] = 0x80;
    if(mods & 0x40) s[VK_CONTROL] = s[VK_MENU] = s[VK_RMENU] = s[VK_LCONTROL] = 0x80;      /* (AltGr) */
    if(locks & 2) s[VK_CAPITAL] = 1;
    s[vk & 255] |= 0x80;
    return ToUnicodeEx(vk, scan, s, o, 7, keep ? 0 : 4, l);
}
int OsKeyLetter(int usage, int mods, int locks, int press, uint16_t two[2]) {   /* how many letters, or -1 */
    static struct { int usage, mods, locks; } dead;
    WCHAR o[8] = {0}; int n;
    if(!((usage >= 0x04 && usage <= 0x27) || (usage >= 0x2C && usage <= 0x38) || usage == 0x64)) { if(press && usage < 0xE0) dead.usage = 0; return -1; }
    if(press && dead.usage) {
        Letter(dead.usage, dead.mods, dead.locks, o, true);     /* the accent, then the letter: one letter, or both */
        n = Letter(usage, mods, locks, o, true); dead.usage = 0;
        if(n < 0) { WCHAR x[8]; while(Letter(0x2C, 0, 0, x, true) < 0); n = 1; }
    } else {
        n = Letter(usage, mods, locks, o, false);
        if(n < 0 && press) { dead.usage = usage; dead.mods = mods; dead.locks = locks; }
        if(n < 0) return 0;
    }
    two[0] = o[0]; two[1] = o[1];
    return n > 2 ? 2 : n;
}

/* ---- the messages ---- */
static struct { int x, y; float fx, fy; bool on; } Sent;        /* where a program put the pointer: that point is told as it gave it */
static int ByX, ByY, Sets; static float PartX, PartY;           /* moved by programs so far, and the part of a pixel that Windows' pointer cannot show */
static POINT Seen = {-1, -1};                                   /* the pointer's last place on the monitor */
static ULONGLONG HeldAt; static int Holds; static bool Held;    /* a game moves it all the time: it stays inside, not shown */
static bool MayMove(HWND w) { return !Background && !IsIconic(w) && (GetForegroundWindow() == w || OsOptionText("testplace")); }
static void HoldIn(HWND w) { RECT c; GetClientRect(w, &c); MapWindowPoints(w, NULL, (POINT *)&c, 2); ClipCursor(&c); }
static void LetGo(HWND w) { Holds = 0; if(Held) { Held = false; ClipCursor(NULL); PostMessageW(w, WM_POINTER, 0, 0); } }
static ULONGLONG Moved; static bool Idle;                      /* full screen: Windows' pointer goes when it has not moved for 3 s */
static bool Arrow(void) { return PointerWanted && !Held && !Idle; }
static void Mouse(HWND w, LPARAM l, WPARAM keys, int wheel) {
    RECT c; D2D1_RECT_F r; OsInput e; memset(&e, 0, sizeof(e));
    static LPARAM at = -1;
    if(l != at) { at = l; Moved = GetTickCount64(); if(Idle) { Idle = false; PostMessageW(w, WM_POINTER, 0, 0); } }
    GetClientRect(w, &c); Place(c.right, c.bottom, &r);
    float x = (GET_X_LPARAM(l) + PartX - r.left) / (r.right - r.left), y = (GET_Y_LPARAM(l) + PartY - r.top) / (r.bottom - r.top);
    e.bx = ByX; e.by = ByY; e.sets = Sets;
    if(Sent.on && Sent.x == GET_X_LPARAM(l) && Sent.y == GET_Y_LPARAM(l)) x = Sent.fx, y = Sent.fy; else Sent.on = false;
    e.kind = OSI_MOUSE; e.x = x < 0 ? 0 : x > 1 ? 1 : x; e.y = y < 0 ? 0 : y > 1 ? 1 : y; e.wheel = wheel;
    e.buttons = ((keys & MK_LBUTTON) != 0) | ((keys & MK_RBUTTON) != 0) << 1 | ((keys & MK_MBUTTON) != 0) << 2 | ((keys & MK_XBUTTON1) != 0) << 3 | ((keys & MK_XBUTTON2) != 0) << 4;
    Put(&e);
}
enum { M_FULL = 0x100, M_COPY = 0x110, M_PASTE = 0x120, M_SIZE = 0x130, M_STOP = 0x140, M_FOLDER = 0x150 };
static LRESULT CALLBACK Proc(HWND w, UINT m, WPARAM p, LPARAM l) {
    switch(m) {
    case WM_KEYDOWN: case WM_SYSKEYDOWN: case WM_KEYUP: case WM_SYSKEYUP: {
        bool on = m == WM_KEYDOWN || m == WM_SYSKEYDOWN; int scan = l >> 16 & 127, ext = l >> 24 & 1, alt = l >> 29 & 1;
        if(on && (l >> 30 & 1)) return 0;                       /* Windows' repeats: MMBasic has its own */
        if(p == VK_CONTROL && !ext) {                           /* AltGr comes as Ctrl and Alt: that Ctrl is not pressed */
            MSG n;
            if(PeekMessageW(&n, w, WM_KEYFIRST, WM_KEYLAST, PM_NOREMOVE) && (n.message == m || n.message == WM_SYSKEYDOWN || n.message == WM_KEYDOWN || n.message == WM_KEYUP || n.message == WM_SYSKEYUP)
                && n.wParam == VK_MENU && (n.lParam >> 24 & 1) && n.time == (DWORD)GetMessageTime()) return 0;
        }
        if(p == VK_F4 && alt) { if(on) PostMessageW(w, WM_CLOSE, 0, 0); return 0; }
        if(p == VK_RETURN && alt && !(Mods & 0x40)) { if(on) SetFull(!FullScreen); return 0; }
        if(p == VK_SPACE && alt) return DefWindowProcW(w, m, p, l);
        if(on && (p == 'V' || p == 'C') && (Mods & 0x11) && (Mods & 0x22) && !alt) { if(p == 'V') PasteText(); else CopyPicture(); return 0; }
        /* Ctrl+V and Shift+Insert too where text is typed; the editor has its own Ctrl+V, and a program that reads the keys gets them */
        if(on && !alt && WinPasteTo && WinPasteTo != PASTE_TEXT && p == 'V' && (Mods & 0x11) && !(Mods & 0x22)) { PasteText(); return 0; }
        if(on && !alt && WinPasteTo && p == VK_INSERT && ext && (Mods & 0x22) && !(Mods & 0x11)) { PasteText(); return 0; }
        if(p == VK_PAUSE) scan = 0x45, ext = 0;
        if(p == VK_NUMLOCK) scan = 0x45, ext = 1;
        if(p == VK_CANCEL) scan = 0x46, ext = 1;
        if(p == VK_SNAPSHOT && !on) { Key(0x37, 1, true); ext = 1; scan = 0x37; }     /* (only its release is told) */
        Key(scan, ext, on);
        return 0;
    }
    case WM_CHAR: case WM_SYSCHAR: case WM_DEADCHAR: case WM_SYSDEADCHAR: return 0;
    case WM_INPUTLANGCHANGE: Layout = GetKeyboardLayout(0); break;
    case WM_KILLFOCUS: LetGo(w); AllUp(); break;
    case WM_SETFOCUS: Layout = GetKeyboardLayout(0); Report(); break;
    case WM_MOUSEMOVE: {                                        /* (Windows says so too when the window moves or changes size under a mouse at rest) */
        POINT q = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        if(MayMove(w)) { GetCursorPos(&q); ScreenToClient(w, &q); l = MAKELPARAM(q.x, q.y); }      /* (where it is now: the message can be older than what a program did) */
        ClientToScreen(w, &q);
        if(q.x == Seen.x && q.y == Seen.y && !Sent.on) return 0;
        Seen = q; Mouse(w, l, p, 0); return 0;
    }
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN: case WM_XBUTTONDOWN: SetCapture(w); Mouse(w, l, p, 0); return m == WM_XBUTTONDOWN;
    case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_MBUTTONUP: case WM_XBUTTONUP: if(!(p & (MK_LBUTTON | MK_RBUTTON | MK_MBUTTON | MK_XBUTTON1 | MK_XBUTTON2))) ReleaseCapture(); Mouse(w, l, p, 0); return m == WM_XBUTTONUP;
    case WM_MOUSEWHEEL: {
        static int rest; POINT q = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        ScreenToClient(w, &q); rest += GET_WHEEL_DELTA_WPARAM(p);
        if(rest / WHEEL_DELTA) Mouse(w, MAKELPARAM(q.x, q.y), GET_KEYSTATE_WPARAM(p), rest / WHEEL_DELTA);
        rest %= WHEEL_DELTA;
        return 0;
    }
    case WM_SETCURSOR:
        if(LOWORD(l) == HTCLIENT) { SetCursor(Arrow() ? LoadCursorW(NULL, (LPCWSTR)IDC_ARROW) : NULL); return TRUE; }
        break;
    case WM_POINTER: { POINT q; GetCursorPos(&q); if(WindowFromPoint(q) == w) SetCursor(Arrow() ? LoadCursorW(NULL, (LPCWSTR)IDC_ARROW) : NULL); return 0; }
    case WM_TIMER: OsTitleTick(); if(Holds && GetTickCount64() - HeldAt > 1000) LetGo(w); if(FullScreen && !Idle && GetTickCount64() - Moved > 3000) { Idle = true; PostMessageW(w, WM_POINTER, 0, 0); } return 0;
    case WM_POINTAT: {                                          /* a program moves the mouse */
        RECT c; D2D1_RECT_F r; POINT q;
        Sets++;
        if(!MayMove(w)) return 0;
        GetClientRect(w, &c); GetCursorPos(&q); ScreenToClient(w, &q);
        if(!PtInRect(&c, q)) return 0;
        Place(c.right, c.bottom, &r);
        Sent.fx = (LOWORD(l) + 0.5f) / LOWORD(p); Sent.fy = (HIWORD(l) + 0.5f) / HIWORD(p);
        q.x = Sent.x = (int)(r.left + Sent.fx * (r.right - r.left)); q.y = Sent.y = (int)(r.top + Sent.fy * (r.bottom - r.top)); Sent.on = true;
        PartX = PartY = 0; Seen.x = Seen.y = -1;
        ClientToScreen(w, &q); SetCursorPos(q.x, q.y);
        return 0;
    }
    case WM_POINTBY: {                                          /* or by so much */
        RECT c; D2D1_RECT_F r; POINT q;
        int dx = GET_X_LPARAM(l), dy = GET_Y_LPARAM(l);
        ByX += dx; ByY += dy;
        if(!MayMove(w)) return 0;
        GetClientRect(w, &c); GetCursorPos(&q); ScreenToClient(w, &q);
        if(!PtInRect(&c, q)) return 0;
        Place(c.right, c.bottom, &r);
        float x = q.x + PartX + dx * (r.right - r.left) / LOWORD(p), y = q.y + PartY + dy * (r.bottom - r.top) / HIWORD(p);
        q.x = lroundf(x); q.y = lroundf(y); PartX = x - q.x; PartY = y - q.y; Sent.on = false;
        ClientToScreen(w, &q); Seen = q; SetCursorPos(q.x, q.y);
        HeldAt = GetTickCount64();
        if(!Held && ++Holds > 3) { Held = true; HoldIn(w); PostMessageW(w, WM_POINTER, 0, 0); }
        return 0;
    }
    case WM_INPUT: OsPadInput((uint64_t)l); break;
    case WM_INPUT_DEVICE_CHANGE: OsPadChange((uint64_t)l, p == GIDC_ARRIVAL); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: ValidateRect(w, NULL); InterlockedExchange(&Redraw, 1); SetEvent(FrameEvent); return 0;
    case WM_ENTERSIZEMOVE: GetClientRect(w, &Entered); break;
    case WM_EXITSIZEMOVE: { RECT c; GetClientRect(w, &c); if(c.right != Entered.right || c.bottom != Entered.bottom) Sized = true; PlaceKeep(); break; }
    case WM_MOVE: if(Held) HoldIn(w); break;
    case WM_SIZE: if(Held) HoldIn(w); InterlockedExchange(&Redraw, 1); SetEvent(FrameEvent); break;
    case WM_GETMINMAXINFO: ((MINMAXINFO *)l)->ptMinTrackSize = {240, 180}; return 0;
    case WM_DPICHANGED: { RECT *r = (RECT *)l; SetWindowPos(w, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE); return 0; }
    case WM_NATURAL:
        if((int)p == NatW && (int)l == NatH) return 0;
        NatW = (int)p; NatH = (int)l;
        if(!Sized && !FullScreen && !IsZoomed(w)) SizeFor(NatW, NatH);
        InterlockedExchange(&Redraw, 1);
        return 0;
    case WM_FULL: SetFull((int)p); return 0;
    case WM_TITLE: SetWindowTextW(w, (LPCWSTR)l); return 0;
    case WM_COPYTEXT: return CopyText((ClipArg *)l);
    case WM_GIVETEXT: { static char *kept; free(kept); return (LRESULT)(kept = ClipText((int *)l)); }
    case WM_SYSCOMMAND:
        switch(p & 0xFFF0) {
        case M_FULL: SetFull(!FullScreen); return 0;
        case M_COPY: CopyPicture(); return 0;
        case M_PASTE: PasteText(); return 0;
        case M_SIZE: Sized = false; SetFull(0); ShowWindow(w, SW_RESTORE); SizeFor(NatW, NatH); PlaceKeep(); return 0;
        case M_STOP: { OsInput e; memset(&e, 0, sizeof(e)); e.kind = OSI_BREAK; Put(&e); return 0; }
        case M_FOLDER: { WCHAR d[MAX_PATH * 2]; MultiByteToWideChar(CP_UTF8, 0, OsHomeDir(), -1, d, MAX_PATH * 2); ShellExecuteW(w, L"open", d, NULL, NULL, SW_SHOWNORMAL); return 0; }
        case SC_KEYMENU: if(l != ' ') return 0; break;
        case SC_SCREENSAVE: case SC_MONITORPOWER: if(OsKeepAwake) return 0; break;
        }
        break;
    case WM_CLOSE: {
        const char *q = OsCloseQuestion();
        if(q) { WCHAR t[300]; MultiByteToWideChar(CP_UTF8, 0, q, -1, t, 300); if(MessageBoxW(w, t, L"MMBasic", MB_OKCANCEL | MB_ICONWARNING | MB_DEFBUTTON2) != IDOK) return 0; }
        Closing = 1;
        OsExit(0);
        return 0;
    }
    case WM_ENDSESSION: if(p) OsExit(0); return 0;
    }
    return DefWindowProcW(w, m, p, l);
}

volatile int OsKeepAwake;
void OsWindowOpen(void) {                       /* in the first thread, before MMBasic starts */
    WNDCLASSEXW c = {sizeof(c)};
    InitializeCriticalSection(&FrameLock);
    FrameEvent = CreateEventW(NULL, FALSE, FALSE, NULL);
    Background = OsOptionText("background") != NULL;
    c.lpfnWndProc = Proc; c.hInstance = GetModuleHandleW(NULL); c.lpszClassName = L"MMBasic"; c.style = CS_HREDRAW | CS_VREDRAW;
    c.hIcon = (HICON)LoadImageW(c.hInstance, MAKEINTRESOURCEW(1), IMAGE_ICON, 0, 0, LR_DEFAULTSIZE | LR_SHARED);
    c.hIconSm = (HICON)LoadImageW(c.hInstance, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
    RegisterClassExW(&c);
    HWND w = CreateWindowExW(Background ? WS_EX_NOACTIVATE : 0, c.lpszClassName, L"MMBasic", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 816, 639, NULL, NULL, c.hInstance, NULL);
    if(!w) OsFatal("Windows would not open a window.");
    BOOL dark = TRUE; DwmSetWindowAttribute(w, 20, &dark, sizeof(dark));       /* (a dark title, where Windows has them) */
    HMENU s = GetSystemMenu(w, FALSE);
    AppendMenuW(s, MF_SEPARATOR, 0, NULL);
    AppendMenuW(s, MF_STRING, M_FULL, L"Full screen\tAlt+Enter");
    AppendMenuW(s, MF_STRING, M_SIZE, L"Best window size");
    AppendMenuW(s, MF_STRING, M_COPY, L"Copy picture\tCtrl+Shift+C");
    AppendMenuW(s, MF_STRING, M_PASTE, L"Paste text\tCtrl+V");
    AppendMenuW(s, MF_STRING, M_STOP, L"Stop the program");
    AppendMenuW(s, MF_STRING, M_FOLDER, L"Open the A: folder");
    Wnd = w;
    PlaceAsKept();
    if(!Sized) SizeFor(NatW, NatH);
    Layout = GetKeyboardLayout(0);
    SetTimer(w, 1, 1000, NULL);
    OsPadStart(w);
    HANDLE t = CreateThread(NULL, 1 << 20, Draw, NULL, 0, NULL);
    SetThreadPriority(t, THREAD_PRIORITY_ABOVE_NORMAL); CloseHandle(t);
    ShowWindow(w, Background ? SW_SHOWNOACTIVATE : SW_SHOWNORMAL);
    if(!Background) SetForegroundWindow(w);
}
void OsWindowRun(void) {
    MSG m;
    while(GetMessageW(&m, NULL, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); }
}
