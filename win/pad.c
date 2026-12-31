/* The game controllers and the mouse. Each controller is a USB device to the CMM2's code (USBGamepad.c), which knows a
   PlayStation, Switch or generic one by its vendor and product and reads its reports; these are the calls of TinyUSB that
   it makes. They run in the interrupt. */
#include "MMBasic_Includes.h"
#include "Hardware_Includes.h"
#include "tusb.h"
#include "keyboard.h"
#include "USBGamepad.h"
#include "USBMouse.h"
#include "os.h"
static uint16_t Vid[32], Pid[32]; static int8_t Slot[32];           /* by the number os_pad.cpp gives it; its slot + 1 (an Xbox one's) */
static uint8_t There[32], Mounted[32];                              /* outlasts a restart of MMBasic: the pads are still there */

bool tuh_vid_pid_get(uint8_t a, uint16_t *v, uint16_t *p) { *v = Vid[a & 31]; *p = Pid[a & 31]; return true; }
uint8_t tuh_hid_interface_protocol(uint8_t a, uint8_t i) { (void)a; (void)i; return HID_ITF_PROTOCOL_NONE; }
bool tuh_hid_send_ready(uint8_t a, uint8_t i) { (void)a; (void)i; return true; }
bool tuh_hid_send_report(uint8_t a, uint8_t i, uint8_t id, const void *r, uint16_t len) { (void)i; return OsPadSend(a, id, r, len); }
void WinPadRumble(int a, int left, int right) { OsPadRumble(a, left, right); }

static void Mount(int a) {
    if(There[a] == 2) { int s = USBGamepadXInputMount(a, false); Slot[a] = s + 1; Mounted[a] = s >= 0; }
    else { extern void tuh_hid_mount_cb(uint8_t, uint8_t, uint8_t const *, uint16_t); tuh_hid_mount_cb(a, 0, NULL, 0); Mounted[a] = 1; }
}
void PadsReset(void) { memset(Mounted, 0, sizeof(Mounted)); memset(Slot, 0, sizeof(Slot)); }
void PadTick(void) {
    OsPad e;
    for(int a = 1; a < 32; a++) if(There[a] && !Mounted[a]) Mount(a);
    while(OsPadGet(&e)) {
        int a = e.id & 31;
        if(e.kind == OSP_ATTACH) { Vid[a] = e.vid; Pid[a] = e.pid; There[a] = e.xbox ? 2 : 1; Mount(a); }
        else if(e.kind == OSP_DETACH) {
            if(There[a] == 2) { if(Mounted[a]) USBGamepadXInputDetached(Slot[a] - 1); }
            else { extern void tuh_hid_umount_cb(uint8_t, uint8_t); if(Mounted[a]) tuh_hid_umount_cb(a, 0); }
            There[a] = Mounted[a] = 0;
        } else if(There[a] == 2) { if(Mounted[a]) USBGamepadXInputReport(e.data, e.len, Slot[a] - 1); }
        else { extern void tuh_hid_report_received_cb(uint8_t, uint8_t, uint8_t const *, uint16_t); tuh_hid_report_received_cb(a, 0, e.data, e.len); }
    }
}
