/* The picture: what the display controller would be showing, handed to the window at the end of each frame, before the
   frame's event lets anything change it. In the interrupt thread, the interpreter stopped: only copied here. */
#include "main.h"
#include "ltdc.h"
#include "os.h"
#include "hw.h"
extern LTDC_HandleTypeDef hltdc; extern volatile uint32_t LayerClut[2][256]; extern volatile int LayerShown[2];
extern int VideoMode, ModeHs; int ModeRowScale(int mode);
void LayerFrame(void) {
    OsFrame f; LTDC_LayerCfgTypeDef *a = &hltdc.LayerCfg[0], *b = &hltdc.LayerCfg[1]; static int nw, nh;
    int w = a->ImageWidth, h = a->ImageHeight, two = LayerShown[1] && a->PixelFormat == LTDC_PIXEL_FORMAT_ARGB4444;
    if(!OsWindowThere() || !LayerShown[0] || !w || !h) return;
    int hs = ModeHs > 1 ? ModeHs : ModeRowScale(VideoMode);
    if(WinHwChanged()) {                        /* a program has set the display controller itself */
        uint32_t size;
        if(!WinHwPicture(&f, &size, &hs)) return;
        if(f.w * hs != nw || f.h != nh) { nw = f.w * hs; nh = f.h; OsWindowPicture(nw, nh); }
        if(!OsFrameBegin(&f, size)) return;
        WinHwFill(&f); f.back = LTDC->BCCR & 0xFFFFFF; memset(f.clut, 0, sizeof(f.clut));
        OsFrameEnd(&f);
        return;
    }
    if(w * hs != nw || h != nh) { nw = w * hs; nh = h; OsWindowPicture(nw, nh); }
    uint32_t n = (uint32_t)w * h, bytes; int each;
    f.w = w; f.h = h;
    if(a->PixelFormat == LTDC_PIXEL_FORMAT_L8) f.kind = OSK_L8, each = 1;
    else if(a->PixelFormat == LTDC_PIXEL_FORMAT_RGB565) f.kind = OSK_565, each = 2;
    else if(a->PixelFormat == LTDC_PIXEL_FORMAT_ARGB4444) f.kind = OSK_4444X2, each = 2;
    else f.kind = OSK_8888, each = 4;
    bytes = n * each * (f.kind == OSK_4444X2 ? 2 : 1);
    if(!OsFrameBegin(&f, bytes)) return;
    memcpy(f.raw, (void *)(uintptr_t)LTDC_Layer1->CFBAR, n * each);
    if(f.kind == OSK_4444X2) { if(two) memcpy(f.raw + n * 2, (void *)(uintptr_t)LTDC_Layer2->CFBAR, n * 2); else memset(f.raw + n * 2, 0, n * 2); }
    f.back = (uint32_t)hltdc.Init.Backcolor.Red << 16 | hltdc.Init.Backcolor.Green << 8 | hltdc.Init.Backcolor.Blue;
    if(f.kind == OSK_L8) for(int i = 0; i < 256; i++) f.clut[i] = LayerClut[0][i] & 0xFFFFFF;
    else memset(f.clut, 0, sizeof(f.clut));
    OsFrameEnd(&f);
}
