/* the window's file, the keyboard's, the pads' and the clipboard's of one another */
#ifndef KEYS_H
#define KEYS_H
#include <stdint.h>
extern int KeysOdd; int KeysOddKey(unsigned code, unsigned state, int *mods);      /* an on-screen keyboard has the keys */
void KeysMake(void);                            /* os_keys.c: what each key gives with this PC's layout, all of it asked again */
void KeysCheck(void);                           /* ... if another of its layouts has been chosen */
void OsXOpen(void);                             /* os_clip.c: at the start */
void OsClipPicture(uint32_t *px, int w, int h); /* os_clip.c: takes px, from malloc */
void OsPadOpen(void);                           /* os_pad.c, all in the window's thread */
void OsPadEvent(const union SDL_Event *e);
int OsPadTick(void);
#endif
