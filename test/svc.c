/* svc.c: every service of the table (Inc/cmm2img.h, version 27) called and its answer checked. test/apps.py builds and runs it.
     RUN "svc.app"              the checks: a line for each that is wrong, and the count at the end
     RUN "svc.app", net PORT    the network's, against test/apps.py's echo servers on this PC
     RUN "svc.app", tls HOST PEM   an HTTPS answer's first line, the certificate checked against PEM's roots
     RUN "svc.app", write|null|jump|abort|divide|stack|spin|sound   ends as each says: for the loader's own checks */
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <setjmp.h>
#include <signal.h>
#include "cmm2.h"
static int good, bad;
#define T(x) do { if(x) good++; else { bad++; printf("line %d: %s\n", __LINE__, #x); } } while(0)
#define I(x, v) do { long long a_ = (x), b_ = (v); if(a_ == b_) good++; else { bad++; printf("line %d: %s is %lld, not %lld\n", __LINE__, #x, a_, b_); } } while(0)
#define S(x, v) do { const char *a_ = (x); if(!strcmp(a_, v)) good++; else { bad++; printf("line %d: %s is \"%s\", not \"%s\"\n", __LINE__, #x, a_, v); } } while(0)
static volatile int frames, fills, phase;
static uint8_t back[320 * 200];
static cmm2_video V;
static void hook(void) { frames++; cmm2->dma2d_copy(back, 320, V.fb, V.pitch, 320, 200); if(V.copies == 2) cmm2->dma2d_copy_nc(back, 320, V.fb + V.width, V.pitch, 320, 200); }
static void fill(int16_t *b, uint32_t n) { fills++; for(uint32_t i = 0; i < n; i++) { b[2 * i] = (phase & 63) < 32 ? 4000 : -4000; b[2 * i + 1] = (phase & 31) < 16 ? 4000 : -4000; phase++; } }
static void ms(int n) { uint64_t t = cmm2->micros() + n * 1000; while(cmm2->micros() < t) { cmm2->poll(); cmm2->delay_us(500); } }

static void console(void) {
    cmm2->con_puts("con_puts, "); cmm2->con_putc('o'); cmm2->con_putc('k'); cmm2->con_puts("\r\n");
    I(cmm2->con_getc(), -1); I(cmm2->poll(), 0); I(cmm2->break_take(), 0); T(cmm2->cpu_hz() >= 400000000u); I(cmm2->version, 27); I(cmm2->size, sizeof(struct cmm2_services));
    uint64_t a = cmm2->micros(); cmm2->delay_us(20000); a = cmm2->micros() - a; T(a >= 20000 && a < 24000);
    int d[6]; cmm2->datetime(d); T(d[0] >= 2026 && d[1] >= 1 && d[1] <= 12 && d[2] >= 1 && d[2] <= 31 && d[3] < 24 && d[4] < 60 && d[5] < 60);
    char tz[48]; int z = cmm2->clock_zone(tz, sizeof(tz)); long long u = cmm2->clock_utc(); struct tm t = {0};
    T(tz[0] != 0); t.tm_year = d[0] - 1900; t.tm_mon = d[1] - 1; t.tm_mday = d[2]; t.tm_hour = d[3]; t.tm_min = d[4]; t.tm_sec = d[5]; t.tm_isdst = -1;
    T(llabs((long long)mktime(&t) - u) <= 1); T(llabs(cmm2->clock_to_utc(u + z) - u) <= 0); T(llabs((long long)time(NULL) - u) <= 1);
    I(cmm2->rtc_alarm(1, (d[3] + 12) % 24, 0, 0), 0); I(cmm2->rtc_alarm(2, 0, 0, 0), 0); I(cmm2->rtc_alarm(0, 0, 0, 0), 0); I(cmm2->rtc_alarm(9, 0, 0, 0), -3);
}
static void files(void) {
    char b[300]; cmm2_stat st; cmm2_dirent e; int h, d, n = 0;
    cmm2->file_remove("A:/svc_d/two.txt"); cmm2->file_remove("A:/svc_d/one.txt"); cmm2->file_remove("A:/svc_d");
    I(cmm2->dir_make("A:/svc_d"), 0); I(cmm2->dir_make("A:/svc_d"), -8);
    I(h = cmm2->file_open("A:/svc_d/one.txt", CMM2_O_WRITE | CMM2_O_CREATE), 0); I(cmm2->file_write(h, "hello world", 11), 11); I(cmm2->file_tell(h), 11); I(cmm2->file_size(h), 11);
    I(cmm2->file_sync(h), 0); I(cmm2->file_seek(h, 5), 0); I(cmm2->file_truncate(h), 0); I(cmm2->file_close(h), 0);
    I(h = cmm2->file_open("A:/svc_d/one.txt", CMM2_O_WRITE | CMM2_O_APPEND), 0); I(cmm2->file_write(h, "!!", 2), 2); I(cmm2->file_close(h), 0);
    I(cmm2->file_stat("A:/svc_d/one.txt", &st), 0); I(st.size, 7); I(st.is_dir, 0); T(st.year >= 2026); I(cmm2->file_stat("A:/svc_d", &st), 0); I(st.is_dir, 1); I(cmm2->file_stat("A:/svc_d/none", &st), -4);
    I(cmm2->file_rename("A:/svc_d/one.txt", "A:/svc_d/two.txt"), 0); I(cmm2->file_open("A:/svc_d/one.txt", CMM2_O_READ), -4);
    I(h = cmm2->file_open("A:/svc_d/two.txt", CMM2_O_READ), 0); memset(b, 0, sizeof(b)); I(cmm2->file_read(h, b, 100), 7); S(b, "hello!!"); I(cmm2->file_truncate(h), -7); I(cmm2->file_close(h), 0);
    I(d = cmm2->dir_open("A:/svc_d"), 0); while(cmm2->dir_read(d, &e) == 1) { n++; S(e.name, "two.txt"); I(e.size, 7); I(e.is_dir, 0); } I(n, 1); I(cmm2->dir_close(d), 0);
    I(cmm2->dir_current(b, sizeof(b)), 0); I(cmm2->dir_change("A:/svc_d"), 0); char c[300]; I(cmm2->dir_current(c, sizeof(c)), 0); T(!strcasecmp(c, "A:/SVC_D")); I(cmm2->dir_current(c, 3), -3);
    I(cmm2->file_stat("two.txt", &st), 0); I(cmm2->dir_change(b), 0); I(cmm2->file_remove("A:/svc_d/two.txt"), 0); I(cmm2->file_remove("A:/svc_d"), 0);
    I(cmm2->file_open("Z:/nowhere/x", CMM2_O_READ) < 0, 1); int hs[9], k; for(k = 0; k < 9; k++) if((hs[k] = cmm2->file_open("svc.app", CMM2_O_READ)) < 0) break; I(k, 8); while(k--) cmm2->file_close(hs[k]);
    FILE *f = fopen("A:/svc_t.txt", "w+"); T(f != NULL); fprintf(f, "%d %s %.3f\n%x\n", 42, "words", 2.5, 255); rewind(f); int i; char w[20]; double v; unsigned x;
    I(fscanf(f, "%d %19s %lf %x", &i, w, &v, &x), 4); I(i, 42); S(w, "words"); T(v == 2.5); I(x, 255); fclose(f); I(remove("A:/svc_t.txt"), 0);
}
static void memory(void) {
    uint8_t a[100], b[100]; for(int i = 0; i < 100; i++) a[i] = i; cmm2->mem_copy(b, a, 100); I(memcmp(a, b, 100), 0); cmm2->mem_move(b + 3, b, 90); I(b[92], 89); cmm2->mem_fill(b, 7, 100); I(b[99], 7);
    void *p = cmm2->alloc(100000); T(p != NULL); memset(p, 1, 100000); cmm2->release(p); T(cmm2->alloc(0x7FFFFFFF) == NULL);
    char *big = malloc(100 << 20); T(big != NULL); if(big) { big[(100 << 20) - 1] = 1; free(big); }
    const struct cmm2_libm *m = cmm2->libm; T(m->sin(1) == sin(1) && m->pow(2, 10) == 1024 && m->fmod(7, 4) == 3 && m->floor(-1.5) == -2 && m->atan2(1, 1) > .785);
    volatile int zero = 0, least = 0x80000000, less = -1; volatile unsigned uz = 0; I(5 / zero, 0); volatile unsigned uq = 5u / uz; I(uq, 0); I(5 % zero, 5); I(least / less, least); volatile long long lz = 0; I(7LL / lz, 0);      /* as an ARM divides */
}
/* malloc, realloc and free in any order, while the program takes memory by sbrk itself, as the browser does: every byte of all of it stays as it was written */
void *sbrk(ptrdiff_t n);
static void heap(void) {
    static struct { uint8_t *p; int n; } s[400], own[40]; unsigned r = 1; int wrong = 0, owned = 0; size_t was = mallinfo().uordblks;
    for(int i = 0; i < 60000; i++) {
        r = r * 1103515245u + 12345; int k = (r >> 8) % 400, n = (r >> 17) % 7 ? (r >> 20) % 300 : (r >> 12) % 20000; uint8_t v = (uint8_t)(k * 7 + 1);
        if(i % 1500 == 700 && owned < 40) { n = n * 3 + 1; void *q = sbrk(n); if(q == (void *)-1) wrong++; else { own[owned].p = q; own[owned].n = n; memset(q, 200 + owned % 50, n); owned++; } continue; }
        if(s[k].p) for(int j = 0; j < s[k].n; j++) if(s[k].p[j] != v) { wrong++; break; }
        if(s[k].p && r & 0x40) { int o = s[k].n; uint8_t *q = realloc(s[k].p, n + 1); if(!q) { wrong++; continue; } for(int j = 0; j < o && j <= n; j++) if(q[j] != v) { wrong++; break; } s[k].p = q; }
        else { free(s[k].p); s[k].p = malloc(n + 1); if(!s[k].p) { wrong++; continue; } }
        s[k].n = n + 1; memset(s[k].p, v, n + 1); if((uintptr_t)s[k].p & 15) wrong++;
    }
    for(int k = 0; k < 400; k++) free(s[k].p);
    for(int k = 0; k < owned; k++) for(int j = 0; j < own[k].n; j++) if(own[k].p[j] != 200 + k % 50) { wrong++; break; }
    I(wrong, 0); T(owned >= 39); I(mallinfo().uordblks, was);
}
static void screen(void) {
    int w = 0, h = 0; uint8_t p[12], pal[6] = {255, 0, 0, 0, 0, 255}; uint64_t t;
    I(cmm2->video_mode(3, 8, &V), 0); I(V.width, 320); I(V.height, 200); T(V.fb != NULL && V.pitch >= 320); I(cmm2->video_palette(1, 2, pal), 0); I(cmm2->video_mode(99, 8, &V) < 0, 1);
    cmm2->video_wait(); t = cmm2->micros(); for(int i = 0; i < 20; i++) cmm2->video_wait(); t = cmm2->micros() - t; T(t > 200000 && t < 500000);
    memset(back, 1, sizeof(back)); frames = 0; cmm2->frame_hook(hook); ms(500); cmm2->frame_hook(NULL); T(frames >= 25 && frames <= 60); I(cmm2->dma2d_busy(), 0); I(V.fb[0], 1); I(V.fb[199 * V.pitch + 319], 1); I(cmm2->dma2d_copy(back + 1, 320, V.fb, V.pitch, 320, 10), -1);
    I(cmm2->gfx_read(10, 10, 1, 1, p), 0); I(p[2], 255); I(p[0], 0);
    I(cmm2->video_scaled(1, 16, 2, &V), 0); I(V.width, 400); I(V.height, 300); I(cmm2->video_mode(1, 12, &V), 0); I(V.width, 800);
    I(cmm2->video_mode(1, 16, &V), 0); I(cmm2->gfx_cls(0), 0); I(cmm2->gfx_pixel(5, 6, 0xFF0000), 0); I(((uint16_t *)(V.fb + 6 * V.pitch))[5], 0xF800);
    I(cmm2->gfx_line(0, 20, 50, 20, 1, 0xFF00), 0); I(((uint16_t *)(V.fb + 20 * V.pitch))[50], 0x07E0); I(cmm2->gfx_box(100, 100, 20, 20, 1, 0xFFFFFF, 0xFF), 0); I(((uint16_t *)(V.fb + 110 * V.pitch))[110], 0x001F);
    I(cmm2->gfx_rbox(200, 100, 50, 50, 5, 0xFFFFFF, 0xFF), 0); I(cmm2->gfx_circle(300, 300, 20, 1, 1.0f, 0xFFFFFF, 0xFF0000), 0); I(((uint16_t *)(V.fb + 300 * V.pitch))[300], 0xF800);
    I(cmm2->gfx_triangle(400, 400, 440, 400, 420, 440, 0xFFFFFF, 0xFFFFFF), 0); I(((uint16_t *)(V.fb + 410 * V.pitch))[420], 0xFFFF);
    I(cmm2->gfx_text(500, 20, "Services", "", 3, 1, 0xFFFFFF, 0), 0); I(cmm2->gfx_text(1, 1, "x", "", 60, 1, 0, 0), -4); T(cmm2->io_error()[0] != 0);
    I(cmm2->gfx_font(1, 1, &w, &h), 0); I(w, 8); I(h, 12); I(cmm2->font_size(1, &w, &h), 0); I(w, 8); I(cmm2->font_size(40, &w, &h), -1); I(cmm2->gfx_colour(0xFFFFFF, 0), 0);
    static const uint8_t f8[] = {8, 8, 65, 1, 255, 129, 129, 129, 129, 129, 129, 255}; I(cmm2->font_define(12, f8), 0); I(cmm2->font_size(12, &w, &h), 0); I(h, 8); I(cmm2->gfx_text(600, 100, "A", "", 12, 1, 0xFFFFFF, 0), 0); I(((uint16_t *)(V.fb + 100 * V.pitch))[600], 0xFFFF); I(cmm2->font_define(12, NULL), 0);
    memset(p, 0, 12); p[1] = 255; I(cmm2->gfx_write(700, 100, 1, 1, p), 0); I(((uint16_t *)(V.fb + 100 * V.pitch))[700], 0x07E0);
    cmm2_target g; I(cmm2->gfx_target(&g), 0); I(g.bpp, 16); I(g.width, 800); I(cmm2->basic_cmd("PIXEL 3,3,RGB(BLUE)"), 0); I(((uint16_t *)(V.fb + 3 * V.pitch))[3], 0x001F); I(cmm2->basic_cmd("FROGS 1"), -4);
    char o[256], k[256]; I(cmm2->basic_eval("2+3*4", o), 0); I(atoi(o), 14); I(cmm2->basic_eval("MM.HRES", o), 0); I(atoi(o), 800); T(cmm2->basic_prep("PIXEL \001,\001,\001", k, 256) > 0);
    long long r[10] = {300, 280, 40, 40, 600, 400, 80, 80, -2, 0}; I(cmm2->image_resize(r), 0);
    I(cmm2->gfx_save("A:/svc.png"), 0); cmm2_picture c = {0}; cmm2_picture_info n;
    extern int row(void *, uint32_t, const uint8_t *, uint32_t); extern void *al(uint32_t, void *); extern void fr(void *, void *); extern int rows, red;
    c.file = "A:/svc.png"; c.alloc = al; c.release = fr; c.row = row; c.scale = 1; I(cmm2->picture_info(&c, &n), 0); I(n.width, 800); I(n.height, 600); I(n.kind, CMM2_PICTURE_PNG); I(cmm2->picture_decode(&c), 0); I(rows, 600); I(red, 1); c.file = "svc.app"; I(cmm2->picture_info(&c, &n), CMM2_PICTURE_EKIND); I(cmm2->file_remove("A:/svc.png"), 0);
}
int rows, red;
int row(void *u, uint32_t y, const uint8_t *p, uint32_t w) { rows++; if(y == 6 && w == 800) red = p[20] == 255 && p[21] == 0 && p[23] == 255; return 1; }
void *al(uint32_t n, void *u) { return malloc(n); }
void fr(void *p, void *u) { free(p); }
static const uint8_t midi[] = {'M','T','h','d',0,0,0,6,0,0,0,1,0,96,'M','T','r','k',0,0,0,20, 0,0xC0,0, 0,0x90,60,100, 48,0x80,60,0, 0,0x90,64,100, 48,0x80,64};
static void sound(void) {
    static uint8_t m[64]; memcpy(m, midi, sizeof(midi)); int n = sizeof(midi); m[n++] = 0; m[n++] = 0; m[n++] = 0xFF; m[n++] = 0x2F; m[n++] = 0; m[21] = n - 22;
    int r = cmm2->audio_start(fill); T(r > 44000 && r < 44200); I(cmm2->audio_start(fill), -2); fills = 0; ms(500); T(fills >= 19 && fills <= 25); T(cmm2->sound_state() != 0);
    cmm2->audio_lock(); int f = fills; cmm2->delay_us(80000); I(fills, f); cmm2->audio_unlock(); ms(100); T(fills > f);
    I(cmm2->music_play(m, n, 0, NULL), 0); I(cmm2->music_playing(), 1); cmm2->music_volume(100); cmm2->music_rate(2); ms(200); cmm2->music_pause(1); ms(700); I(cmm2->music_playing(), 1); cmm2->music_pause(0); ms(3000); I(cmm2->music_playing(), 0); cmm2->music_stop(); I(cmm2->music_play(back, 100, 0, NULL), -1);
    cmm2->audio_stop(); I(cmm2->sound_state() & 0xFF, 0);
    void *c = cmm2->opl_new(44100); T(c != NULL); int16_t b[512]; cmm2->opl_write(c, 0x20, 1); cmm2->opl_write(c, 0x40, 16); cmm2->opl_write(c, 0x60, 0xF0); cmm2->opl_write(c, 0x80, 0x77); cmm2->opl_write(c, 0xA0, 0x98); cmm2->opl_write(c, 0x23, 1); cmm2->opl_write(c, 0x43, 0); cmm2->opl_write(c, 0x63, 0xF0); cmm2->opl_write(c, 0x83, 0x77); cmm2->opl_write(c, 0xC0, 0x30); cmm2->opl_write(c, 0xB0, 0x31);
    int most = 0; for(int i = 0; i < 8; i++) { cmm2->opl_generate(c, b, 256); for(int j = 0; j < 512; j++) if(abs(b[j]) > most) most = abs(b[j]); } T(most > 1000); cmm2->opl_free(c);
}
static void inputs(void) {
    int k[7], m[4], x, y, v[6], t[3]; uint8_t r[8]; uint32_t uv;
    I(cmm2->keys_held(k), 0); I(cmm2->keys_raw(r), 0); I(cmm2->mouse(m), 1); cmm2->mouse_set(33, 44); I(cmm2->mouse(m), 1); I(m[0], 33); I(m[1], 44); T(cmm2->gamepad(1, &x, &y) >= -1); T(cmm2->gamepad_axes(1, v) >= -1); I(cmm2->touch(t), 0); I(t[0], -1);
    I(cmm2->pin_setup(6, CMM2_PIN_OUT, 0), 0); cmm2->pin_write(6, 1); I(cmm2->pin_read(6), 1); cmm2->pin_write(6, 0); I(cmm2->pin_read(6), 0); I(cmm2->pin_setup(99, CMM2_PIN_OUT, 0), -1); T(cmm2->gp_pin(6) > 0); I(cmm2->gp_pin(99), 0);
    I(cmm2->pin_setup(26, CMM2_PIN_ANALOG, 0), 0); I(cmm2->adc_read(26, &uv), 0); I(cmm2->pwm_set(2, 1000, 32768), 0); I(cmm2->pwm_stop(2), 0); I(cmm2->led(1), 1); I(cmm2->led(0), 0);
    I(cmm2->i2c_open(0, 100, 100), 0); T(cmm2->i2c_xfer(0, 0x50, NULL, 0, NULL, 0, 1) != 0); I(cmm2->i2c_close(0), 0); I(cmm2->spi_open(0, 1000000, 0), 0); r[0] = 1; I(cmm2->spi_xfer(0, NULL, r, 2), 0); I(r[0], 255); I(cmm2->spi_close(0), 0);
    I(cmm2->com_connected(0), -1); I(cmm2->com_connected(250), 0); T(cmm2->com_connected(1) >= 0); T(cmm2->com_open(3, 9600, 8, 0, 1, 256) < 0); I(cmm2->com_write(1, r, 1) < 0, 1); I(cmm2->com_read(1, r, 1) < 0, 1); I(cmm2->com_avail(1) < 0, 1);
}
static int until(int h, int want) { for(int i = 0; i < 4000; i++) { cmm2->net_poll(); int s = cmm2->sock_state(h); if(s < 0 || (s & want)) return s; cmm2->delay_us(1000); } return -110; }
static void net(int port) {
    uint8_t ip[4], a[16], b[4096], q[4]; int h, u, l, c, p, n;
    I(cmm2->net_poll(), 2); I(cmm2->net_ifconfig(a), 0); T(a[0] != 0); I(cmm2->net_dns("127.0.0.1", ip), 0); I(ip[0], 127); I(ip[3], 1); int r; for(int i = 0; i < 3000 && (r = cmm2->net_dns("localhost", q)) == 1; i++) { cmm2->net_poll(); cmm2->delay_us(1000); } I(r, 0); I(q[0], 127);
    I(h = cmm2->sock_open(1), 0); I(cmm2->sock_connect(h, ip, port), 0); T(until(h, 1) & 1); int sent = 0, got = 0, wrong = 0; static uint8_t big[300000]; for(n = 0; n < 300000; n++) big[n] = n * 7 + (n >> 8);
    uint64_t t = cmm2->micros() + 10000000; while(got < 300000 && cmm2->micros() < t) { cmm2->net_poll(); if(sent < 300000 && (n = cmm2->sock_send(h, big + sent, 300000 - sent > 5000 ? 5000 : 300000 - sent, NULL, 0)) > 0) sent += n; n = cmm2->sock_recv(h, b, sizeof(b), NULL, NULL); if(n > 0) { for(int i = 0; i < n; i++) if(b[i] != big[got + i]) wrong++; got += n; } }
    I(sent, 300000); I(got, 300000); I(wrong, 0); I(cmm2->sock_recv(h, b, 1, NULL, NULL), -11); I(cmm2->sock_close(h), 0);
    I(u = cmm2->sock_open(2), 0); I(cmm2->sock_bind(u, 0), 0); I(cmm2->sock_send(u, (uint8_t *)"datagram", 8, ip, port), 8); T(until(u, 2) & 2); I(cmm2->sock_recv(u, b, 100, q, &p), 8); I(memcmp(b, "datagram", 8), 0); I(q[0], 127); I(p, port); I(cmm2->sock_close(u), 0);
    I(h = cmm2->sock_open(1), 0); I(cmm2->sock_connect(h, ip, 1), 0); I(until(h, 1), -111); I(cmm2->sock_close(h), 0);
    I(l = cmm2->sock_open(1), 0); I(cmm2->sock_bind(l, port + 1), 0); I(cmm2->sock_listen(l, 1), 0); I(cmm2->sock_accept(l, q, &p), -11); I(h = cmm2->sock_open(1), 1); I(cmm2->sock_connect(h, ip, port + 1), 0); T(until(l, 2) & 2); T((c = cmm2->sock_accept(l, q, &p)) >= 0); T(until(h, 1) & 1);
    I(cmm2->sock_send(c, (uint8_t *)"hi", 2, NULL, 0), 2); T(until(h, 2) & 2); I(cmm2->sock_recv(h, b, 10, NULL, NULL), 2); I(cmm2->sock_close(c), 0); T(until(h, 8) & 8); I(cmm2->sock_recv(h, b, 10, NULL, NULL), 0); cmm2->sock_close(h); cmm2->sock_close(l);
    I(h = cmm2->sock_open(1), 0); I(cmm2->sock_tls(h, "x"), -22); I(cmm2->tls_ca("rubbish", 7), -22);         /* (h left open: closed at the end) */
}
static int tls(const char *host, const char *pem) {
    FILE *f = fopen(pem, "rb"); static char ca[400000]; int n, r, h; uint8_t ip[4], b[2000]; if(!f) { printf("no %s\n", pem); return 1; } n = fread(ca, 1, sizeof(ca) - 1, f); fclose(f); ca[n] = 0;
    printf("tls_ca %d\n", cmm2->tls_ca(ca, n + 1)); while((r = cmm2->net_dns(host, ip)) == 1) { cmm2->net_poll(); cmm2->delay_us(1000); } if(r) { printf("dns %d\n", r); return 1; }
    h = cmm2->sock_open(1); printf("sock_tls %d, ", cmm2->sock_tls(h, host)); printf("sock_connect %d\n", cmm2->sock_connect(h, ip, 443)); r = until(h, 1); if(r < 0) { printf("state %d: %s\n", r, cmm2->io_error()); return 1; }
    n = sprintf((char *)b, "GET / HTTP/1.0\r\nHost: %s\r\nUser-Agent: test\r\n\r\n", host); r = cmm2->sock_send(h, b, n, NULL, 0); until(h, 2); n = cmm2->sock_recv(h, b, sizeof(b) - 1, NULL, NULL); if(n > 0) { b[n] = 0; b[strcspn((char *)b, "\r\n")] = 0; printf("%s\n", b); } else printf("recv %d\n", n); return 0;
}
static jmp_buf J;
static int deep(int n) { volatile char b[1000]; b[n % 1000] = n; return n > 0 ? deep(n + 1) + b[5] : 0; }
int main(int argc, char **argv) {
    const char *a = argc > 1 ? argv[1] : "";
    if(!strcmp(a, "write")) *(volatile int *)0x1234 = 1;
    if(!strcmp(a, "null")) printf("%d\n", *(volatile int *)0);
    if(!strcmp(a, "jump")) ((void (*)(void))0x70000000)();
    if(!strcmp(a, "abort")) abort();
    if(!strcmp(a, "stack")) return deep(1);
    if(!strcmp(a, "spin")) for(;;) if(cmm2->poll()) return 3;
    if(!strcmp(a, "hang")) for(;;) { }
    if(!strcmp(a, "sound")) { cmm2->video_mode(3, 8, &V); cmm2->audio_start(fill); cmm2->frame_hook(hook); ms(300); int *p = NULL; return *(volatile int *)p; }
    if(!strcmp(a, "error")) { cmm2->basic_cmd("FROGS"); printf("%s\n", cmm2->io_error()); return 0; }
    if(!strcmp(a, "tls")) return tls(argv[2], argv[3]);
    if(!strcmp(a, "net")) net(atoi(argv[2]));
    else { console(); files(); memory(); heap(); screen(); cmm2->basic_cmd("MODE 1,8"); sound(); inputs(); if(!setjmp(J)) longjmp(J, 1); else good++; }
    printf("%d right, %d wrong\n", good, bad);
    return bad;
}
