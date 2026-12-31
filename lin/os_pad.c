/* The game controllers, for win/pad.c: SDL knows several hundred and which of their buttons is which, so each is given to the CMM2's code as an Xbox pad, whatever
   it is. (The makers' own reports, which that code reads on a CMM2, are not for a program of an ordinary user to have on Linux.) All in the window's thread */
#include <SDL.h>
#include <string.h>
#include "os.h"
#include "keys.h"
#define PADS 4
static OsPad Queue[64]; static volatile uint32_t QHead, QTail;
static void Put(const OsPad *e) { if(QHead - QTail >= 63) return; Queue[QHead & 63] = *e; __sync_synchronize(); QHead = QHead + 1; }
int OsPadGet(OsPad *e) {
    if(QTail == QHead) return 0;
    __sync_synchronize(); *e = Queue[QTail & 63]; __sync_synchronize(); QTail = QTail + 1;
    return 1;
}
typedef struct { uint16_t buttons; uint8_t lt, rt; int16_t lx, ly, rx, ry; } State;       /* as Windows has it, and so the Xbox 360 pad's report */
static struct { SDL_GameController *c; SDL_JoystickID id; int on, rumbled; State was; } Pad[PADS]; static volatile int Rumble[PADS]; static int Test;
static void Report(int i, const State *s) {
    OsPad e = {.kind = OSP_REPORT, .id = 1 + i, .len = 20};
    e.data[1] = 20; memcpy(e.data + 2, s, 12); Put(&e); Pad[i].was = *s;
}
static void Attach(int i) { OsPad e = {.kind = OSP_ATTACH, .id = 1 + i, .xbox = 1, .vid = 0x045E, .pid = 0x028E}; State none = {0}; Pad[i].on = 1; Put(&e); Report(i, &none); }
static void Opened(int dev) {
    char g[40]; SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(dev); int i = Test;
    if(!SDL_IsGameController(dev)) {            /* one it does not know: as most of the simple ones are wired */
        SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(dev), g, sizeof(g)); char m[300];
        snprintf(m, sizeof(m), "%s,Controller,a:b1,b:b2,x:b0,y:b3,leftshoulder:b4,rightshoulder:b5,back:b8,start:b9,leftx:a0,lefty:a1,dpup:h0.1,dpright:h0.2,dpdown:h0.4,dpleft:h0.8,platform:Linux,", g);
        SDL_GameControllerAddMapping(m);
    }
    for(int k = 0; k < PADS; k++) if(Pad[k].on && Pad[k].id == id) return;
    while(i < PADS && Pad[i].on) i++;
    if(i == PADS || (Pad[i].c = SDL_GameControllerOpen(dev)) == NULL) { OsLog("controller %d is not used: %s", dev, i == PADS ? "there are four" : SDL_GetError()); return; }
    Pad[i].id = id; Rumble[i] = Pad[i].rumbled = 0; Attach(i);
    OsLog("controller %d: %s, %04X:%04X", i + 1, SDL_GameControllerName(Pad[i].c), SDL_GameControllerGetVendor(Pad[i].c), SDL_GameControllerGetProduct(Pad[i].c));
}
void OsPadEvent(const SDL_Event *e) {
    if(e->type == SDL_JOYDEVICEADDED) Opened(e->jdevice.which);
    if(e->type == SDL_JOYDEVICEREMOVED) for(int i = Test; i < PADS; i++) if(Pad[i].on && Pad[i].id == e->jdevice.which) {
        OsPad o = {.kind = OSP_DETACH, .id = 1 + i, .xbox = 1}; Put(&o); SDL_GameControllerClose(Pad[i].c); memset(&Pad[i], 0, sizeof(Pad[i])); OsLog("controller %d has gone", i + 1);
    }
}
int OsPadTick(void) {                           /* after the events; how long the window may wait for the next, in ms */
    static const uint8_t b[][2] = {{SDL_CONTROLLER_BUTTON_DPAD_UP, 0}, {SDL_CONTROLLER_BUTTON_DPAD_DOWN, 1}, {SDL_CONTROLLER_BUTTON_DPAD_LEFT, 2}, {SDL_CONTROLLER_BUTTON_DPAD_RIGHT, 3}, {SDL_CONTROLLER_BUTTON_START, 4}, {SDL_CONTROLLER_BUTTON_BACK, 5},
        {SDL_CONTROLLER_BUTTON_LEFTSTICK, 6}, {SDL_CONTROLLER_BUTTON_RIGHTSTICK, 7}, {SDL_CONTROLLER_BUTTON_LEFTSHOULDER, 8}, {SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, 9}, {SDL_CONTROLLER_BUTTON_GUIDE, 10},
        {SDL_CONTROLLER_BUTTON_A, 12}, {SDL_CONTROLLER_BUTTON_B, 13}, {SDL_CONTROLLER_BUTTON_X, 14}, {SDL_CONTROLLER_BUTTON_Y, 15}};
    int any = 0;
    if(Test) {                                  /* -testpad: a button at a time, and the left stick across */
        int n = (int)(OsMicros() / 100000 % 16); State s = {.buttons = n == 11 ? 0 : 1 << n, .lt = n * 16, .lx = n * 4096 - 32768};
        if(!Pad[0].on) Attach(0);
        if(memcmp(&s, &Pad[0].was, sizeof(s))) Report(0, &s);
        any = 1;
    }
    for(int i = Test; i < PADS; i++) if(Pad[i].on) {
        SDL_GameController *c = Pad[i].c; State s = {0}; int w = OsWindowActive() ? Rumble[i] : 0; any = 1;
        for(unsigned k = 0; k < sizeof(b) / sizeof(b[0]); k++) if(SDL_GameControllerGetButton(c, b[k][0])) s.buttons |= 1 << b[k][1];
        s.lt = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERLEFT) >> 7; s.rt = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) >> 7;
        s.lx = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTX); s.ly = ~SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTY);
        s.rx = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_RIGHTX); s.ry = ~SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_RIGHTY);
        if(memcmp(&s, &Pad[i].was, sizeof(s))) Report(i, &s);
        if(w != Pad[i].rumbled) { Pad[i].rumbled = w; SDL_GameControllerRumble(c, (w >> 8 & 255) * 257, (w & 255) * 257, 0); }
    }
    return Test ? 20 : any ? 50 : 250;
}
int OsPadSend(int id, int report, const void *data, int len) { (void)id; (void)report; (void)data; (void)len; return 0; }
void OsPadRumble(int id, int left, int right) { if(id >= 1 && id <= PADS) Rumble[id - 1] = left << 8 | right; }
void OsPadOpen(void) { Test = OsOptionText("testpad") != NULL; if(SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER)) OsLog("no controllers: %s", SDL_GetError()); }
