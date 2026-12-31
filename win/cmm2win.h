/* The head of a program or a module built for MMBasic for Windows (sdk/build.py): the CMM2's cmm2img_header (Inc/cmm2img.h) for
   a 64-bit image. A program is a Windows DLL named name.app, its head the one thing it exports ("cmm2_app"); MMBasic's own
   modules are in the exe, their heads in win/app.c's table. Everything else, the start block and the services, is cmm2img.h's,
   the same file as the CMM2's.  MIT License, as cmm2img.h. */
#ifndef CMM2WIN_H
#define CMM2WIN_H
#include <stdint.h>
#define CMM2WIN_MAGIC "CMM2W64"
/* What only MMBasic for Windows has, besides the CMM2's services: the loader gives a program their table (ext, below) */
typedef struct {
    uint32_t size;                              /* this table's: a later version adds at its end */
    uint32_t (*hw)(uint32_t address);           /* a register is about to be read or written: what was written before is done, and the register
                                                   brought up to date. It gives the address back. sdk/arm.py puts the calls in (cmm2_hw) */
    volatile uint32_t *primask;                 /* 1: interrupts are off (cpsid i) */
} cmm2win_services;
#define CMM2WIN_BASE_APP 0x18000000u            /* where they are linked: below 2 GB, so that a pointer kept in an int is whole */
#define CMM2WIN_BASE_MOD 0x14000000u
#define CMM2WIN_END      0x1F000000u            /* (from CMM2WIN_BASE_MOD to here is kept free for them) */
typedef struct {
    char     magic[8];
    uint32_t api_version;
    uint8_t  kind, flags;                       /* CMM2IMG_KIND_, CMM2IMG_FLAG_ */
    uint16_t has;                               /* 1: ext is there */
    uint32_t stack_size, heap_min;              /* as asked of the CMM2: MMBasic for Windows gives more */
    void    *entry;                             /* _start(cmm2img_start *) */
    const cmm2win_services **ext;               /* where the program keeps their table */
} cmm2win_header;
#endif
