/* for now: no window, no sound, no controllers */
#include <string.h>
#include "os.h"
#include "lin.h"
int OsFrameBegin(OsFrame *f, uint32_t bytes) { (void)f; (void)bytes; return 0; }
void OsFrameEnd(const OsFrame *f) { (void)f; }
int OsInputGet(OsInput *e) { (void)e; return 0; }
int OsPasteGet(int *kind) { (void)kind; return -1; }
int OsPasting(void) { return 0; }
void OsPasteStop(void) {}
int OsKeyLetter(int usage, int mods, int locks, int press, uint16_t two[2]) { (void)usage; (void)mods; (void)locks; (void)press; (void)two; return -1; }
uint32_t OsClipSeq(void) { return 0; }
uint32_t OsClipPut(const char *t, int n) { (void)t; (void)n; return 0; }
const char *OsClipGet(int *n) { *n = 0; return ""; }
void OsWindowMessage(const char *m) { (void)m; }
void OsWindowOpen(void) {}
void OsWindowRun(void) {}
int OsWindowThere(void) { return 0; }
void OsWindowPicture(int w, int h) { (void)w; (void)h; }
void OsWindowFull(int on) { (void)on; }
int OsWindowIsFull(void) { return 0; }
void OsWindowPointer(int s) { (void)s; }
void OsPointerTo(int x, int y, int w, int h) { (void)x; (void)y; (void)w; (void)h; }
void OsPointerBy(int x, int y, int w, int h) { (void)x; (void)y; (void)w; (void)h; }
int OsWindowActive(void) { return 0; }
void OsWindowTitle(const char *t) { (void)t; }
volatile int OsKeepAwake;
void OsSoundOpen(void) {}
void OsSoundKeepOpen(void) {}
int OsSoundQueued(void) { return 0; }
void OsSoundPut(const uint32_t *f, int n) { (void)f; (void)n; }
void OsSoundKeep(const uint32_t *f, int n) { (void)f; (void)n; }
int OsPadGet(OsPad *e) { (void)e; return 0; }
int OsPadSend(int id, int report, const void *data, int len) { (void)id; (void)report; (void)data; (void)len; return 0; }
void OsPadRumble(int id, int l, int r) { (void)id; (void)l; (void)r; }
const char *OsMouseHint(void) { return ""; }
