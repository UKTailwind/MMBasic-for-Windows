/* The FAT file system's calls (ff.h) made with Windows' files: what the CMM2's source uses of FatFs. Drive A: is a folder
   (OsHomeDir), C: is the PC's own C:, as is any other letter a path may give (with OPTION PICOMITE C: is a folder too). The structures are FatFs's, as the source
   reads their size and position fields itself. Names are in the CMM2's character set (code page 437) and in UTF-8 below. */
#include "ff.h"
#include "diskio.h"
#include "os.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>

extern BYTE NotReadyDrive;
int WinDriveThere(int d);
static char Cur[2] = {'A', 0};
static char Cwd[26][300];                       /* each drive's current folder: "" or "/dir/dir" */

static const uint16_t Cp437[128] = {
    0xC7,0xFC,0xE9,0xE2,0xE4,0xE0,0xE5,0xE7,0xEA,0xEB,0xE8,0xEF,0xEE,0xEC,0xC4,0xC5,0xC9,0xE6,0xC6,0xF4,0xF6,0xF2,0xFB,0xF9,0xFF,0xD6,0xDC,0xA2,0xA3,0xA5,0x20A7,0x192,
    0xE1,0xED,0xF3,0xFA,0xF1,0xD1,0xAA,0xBA,0xBF,0x2310,0xAC,0xBD,0xBC,0xA1,0xAB,0xBB,0x2591,0x2592,0x2593,0x2502,0x2524,0x2561,0x2562,0x2556,0x2555,0x2563,0x2551,0x2557,0x255D,0x255C,0x255B,0x2510,
    0x2514,0x2534,0x252C,0x251C,0x2500,0x253C,0x255E,0x255F,0x255A,0x2554,0x2569,0x2566,0x2560,0x2550,0x256C,0x2567,0x2568,0x2564,0x2565,0x2559,0x2558,0x2552,0x2553,0x256B,0x256A,0x2518,0x250C,0x2588,0x2584,0x258C,0x2590,0x2580,
    0x3B1,0xDF,0x393,0x3C0,0x3A3,0x3C3,0xB5,0x3C4,0x3A6,0x398,0x3A9,0x3B4,0x221E,0x3C6,0x3B5,0x2229,0x2261,0xB1,0x2265,0x2264,0x2320,0x2321,0xF7,0x2248,0xB0,0x2219,0xB7,0x221A,0x207F,0xB2,0x25A0,0xA0};
static void ToUtf8(const char *s, char *d, int n) {
    int o = 0;
    for(; *s && o < n - 4; s++) {
        unsigned c = (unsigned char)*s;
        if(c >= 128) c = Cp437[c - 128];
        if(c < 0x80) d[o++] = c;
        else if(c < 0x800) { d[o++] = 0xC0 | c >> 6; d[o++] = 0x80 | (c & 63); }
        else { d[o++] = 0xE0 | c >> 12; d[o++] = 0x80 | (c >> 6 & 63); d[o++] = 0x80 | (c & 63); }
    }
    d[o] = 0;
}
static int FromUtf8(const char *s, char *d, int n) {     /* 0 if a letter is not in the set (it is written as ?) */
    int o = 0, ok = 1;
    while(*s) {
        unsigned c = (unsigned char)*s++, k;
        if(c >= 0xF0) { c &= 7; k = 3; } else if(c >= 0xE0) { c &= 15; k = 2; } else if(c >= 0xC0) { c &= 31; k = 1; } else k = 0;
        while(k-- && (*s & 0xC0) == 0x80) c = c << 6 | (*s++ & 63);
        if(c >= 128) {
            int i;
            for(i = 0; i < 128 && Cp437[i] != c; i++);
            if(i < 128) c = i + 128; else { c = '?'; ok = 0; }
        }
        if(o >= n - 1) { ok = 0; break; }
        d[o++] = c;
    }
    d[o] = 0;
    return ok;
}

int WinToUtf8(const char *s, char *d, int n) { ToUtf8(s, d, n); return 1; }        /* (for lin/) */
int WinFromUtf8(const char *s, char *d, int n) { return FromUtf8(s, d, n); }
int WinFromUtf8N(const char *s, int len, char *d) {      /* what a program printed: any bytes; those that are no letter of UTF-8 stay as they are */
    int o = 0;
    for(int i = 0; i < len; ) {
        unsigned char c = s[i]; int k = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC2 ? 2 : 1, j = 1; char t[8], r[8];
        while(j < k && i + j < len && (s[i + j] & 0xC0) == 0x80) j++;
        if(k == 1 || j < k) { d[o++] = c; i++; continue; }
        memcpy(t, s + i, k); t[k] = 0; i += k;
        FromUtf8(t, r, sizeof(r)); d[o++] = r[0];
    }
    return o;
}
static FRESULT Res(int e) {
    switch(e) {
        case OSE_OK: return FR_OK;
        case OSE_NOFILE: return FR_NO_FILE;
        case OSE_NOPATH: return FR_NO_PATH;
        case OSE_EXISTS: return FR_EXIST;
        case OSE_DENIED: case OSE_FULL: return FR_DENIED;
        case OSE_NAME: return FR_INVALID_NAME;
        case OSE_NOTREADY: return FR_NOT_READY;
    }
    return FR_DISK_ERR;
}

/* a path as FatFs takes it to the drive's letter and an absolute path on it, "/" or "/dir/name", with . and .. done */
static FRESULT Normal(const char *p, char *drv, char *out, int n) {
    char part[300]; int o = 0;
    *drv = *Cur;
    if(p[0] && p[1] == ':') { *drv = p[0] == '0' ? 'A' : p[0] == '1' ? 'C' : toupper((unsigned char)*p); p += 2; }
    if(!isalpha((unsigned char)*drv)) return FR_INVALID_DRIVE;
    if(*drv == 'B') *drv = 'A';                 /* (the PicoMite's letter for its SD card) */
    NotReadyDrive = *drv != 'A';
    out[0] = 0;
    if(*p != '/' && *p != '\\') { strcpy(out, Cwd[*drv - 'A']); o = strlen(out); }
    while(*p) {
        int k = 0;
        while(*p == '/' || *p == '\\') p++;
        while(*p && *p != '/' && *p != '\\') { if(k >= 299) return FR_INVALID_NAME; part[k++] = *p++; }
        part[k] = 0;
        while(k && (part[k - 1] == ' ' || (part[k - 1] == '.' && strcmp(part, ".") && strcmp(part, "..")))) part[--k] = 0;
        if(!k || !strcmp(part, ".")) continue;
        if(!strcmp(part, "..")) { while(o && out[--o] != '/'); out[o] = 0; continue; }
        if(strpbrk(part, "*?:<>|\"")) return FR_INVALID_NAME;
        for(char *q = part; *q; q++) if((unsigned char)*q < 32) return FR_INVALID_NAME;
        if(o + k + 2 > n) return FR_INVALID_NAME;
        out[o++] = '/'; strcpy(out + o, part); o += k;
    }
    if(!o) strcpy(out, "/");
    return FR_OK;
}
/* With OPTION PICOMITE C: is a folder beside drive A:'s, "MMBasic C", made when it is first used: a PicoMite's C: is a USB
   flash drive, which its programs may tidy or empty. The PC's own C: is then the last letter that no drive has, Z: */
extern int PicoFlavour(void);
static const char *PicoCDir(void) {
    static char d[1200];
    if(!*d) { strcpy(d, OsHomeDir()); strcat(d, d[strlen(d) - 1] == '/' ? "MMBasic C" : " C"); OsMkdir(d); }
    return d;
}
static char PicoCLetter(void) {
    static char l;
    if(!l) for(l = 'Z'; l > 'D' && OsDriveThere(l); l--);
    return l;
}
static FRESULT Full(const char *p, char *os) {   /* os: 1200 bytes, a Windows path in UTF-8 */
    char drv, t[600], u[1100];
    FRESULT r = Normal(p, &drv, t, sizeof(t));
    if(r) return r;
    ToUtf8(t, u, sizeof(u));
    if(drv != 'A' && !WinDriveThere(drv)) return FR_INVALID_DRIVE;
    if(drv == 'A') { strcpy(os, OsHomeDir()); if(strcmp(u, "/") || !strcmp(os, "")) strcat(os, u); }
    else if(PicoFlavour() && drv == 'C') { strcpy(os, PicoCDir()); if(strcmp(u, "/")) strcat(os, u); }
#ifdef __linux__                                /* C: is all of this computer, D: and on what is mounted (lin/os_file.c) */
    else { const char *root = OsDriveRoot(PicoFlavour() && drv == PicoCLetter() ? 'C' : drv); if(!root) return FR_INVALID_DRIVE; snprintf(os, 1200, "%s%s", root, u); }
#else
    else sprintf(os, "%c:%s", PicoFlavour() && drv == PicoCLetter() ? 'C' : drv, u);
#endif
    return FR_OK;
}
int FatWindowsPath(const char *p, char *os) {       /* for the rest of the layer */
#ifdef __linux__                                /* (the file's own name, whatever its capitals) */
    char u[1200]; int r = Full(p, u);
    if(!r && OsRealName(u, os) < 0) strcpy(os, u);
    return r;
#else
    return Full(p, os);
#endif
}
/* A CMM2's drives are separate cards; here A: is a folder that C: or D: has too, so a copy must look whether it goes onto itself */
int WinSame(const char *a, const char *b) { char x[1200], y[1200]; return Full(a, x) == FR_OK && Full(b, y) == FR_OK && OsSame(x, y); }
int WinInside(const char *dir, const char *p) {             /* p, which need not be there yet, is the folder dir or somewhere in it */
    char d[1200], q[1200]; char *e;
    if(Full(dir, d) != FR_OK || Full(p, q) != FR_OK) return 0;
    for(;;) {
        if(OsSame(d, q)) return 1;
        if(!(e = strrchr(q, '/')) || !e[1]) return 0;
        if(e == q || e[-1] == ':') e[1] = 0; else *e = 0;   /* ("/" and "C:/" keep theirs) */
    }
}
int FatFolder(const char *p) { char os[1200]; OsStat st; return Full(p, os) == FR_OK && OsFileStat(os, &st) == 0 && st.dir; }
int FatFromWindows(const char *os, char *p, int n) {        /* and the other way: A: for what is in its folder */
    char u[1200]; const char *h = OsHomeDir(); int k = 0;
#ifdef __linux__
    k = strlen(h);
    if(!strncmp(h, os, k) && os[k] == '/') snprintf(u, sizeof(u), "A:%s", os + k); else { const char *r; int d = OsDriveOf(os, &r); snprintf(u, sizeof(u), "%c:%s", d, *r ? r : "/"); }
#else
    while(h[k] && (toupper((uint8_t)h[k]) == toupper((uint8_t)os[k]) || (strchr("/\\", h[k]) && os[k] && strchr("/\\", os[k])))) k++;
    if(!h[k] && (os[k] == '\\' || os[k] == '/')) snprintf(u, sizeof(u), "A:%s", os + k); else snprintf(u, sizeof(u), "%s", os);
#endif
    if(PicoFlavour() && toupper((uint8_t)u[0]) == 'C') u[0] = PicoCLetter();    /* (the PC's own C:) */
    for(char *c = u; *c; c++) if(*c == '\\') *c = '/';
    return strlen(u) >= (unsigned)n || u[1] != ':' || !FromUtf8(u, p, n);
}

static void Info(const OsStat *s, FILINFO *f) {
    memset(f, 0, sizeof(*f));
    f->fsize = s->size;
    f->fdate = s->y < 1980 ? 33 : (s->y - 1980) << 9 | s->mo << 5 | s->d;
    f->ftime = s->y < 1980 ? 0 : s->h << 11 | s->mi << 5 | s->s / 2;
    f->fattrib = (s->readonly ? AM_RDO : 0) | (s->hidden ? AM_HID : 0) | (s->system ? AM_SYS : 0) | (s->dir ? AM_DIR : 0) | (s->archive ? AM_ARC : 0);
    if(!FromUtf8(s->name, f->fname, sizeof(f->fname))) f->fname[sizeof(f->fname) - 1] = 0;
}

#define HND(fp) (*(int64_t *)&(fp)->sect)       /* the Windows handle, where FatFs has a sector number */
#define FA_USED 0x40
static FATFS *Mounted[2];

FRESULT f_mount(FATFS *fs, const TCHAR *path, BYTE opt) {
    int v = path[0] == 'C' || path[0] == '1';
    Mounted[v] = fs;
    if(fs) { fs->fs_type = FS_EXFAT; fs->csize = 8; fs->pdrv = v; fs->id++; }
    if(!v) { extern volatile BYTE SDCardStat; if(!fs) SDCardStat |= STA_NOINIT; else if(opt) SDCardStat = 0; }     /* read: "Ready" */
    return FR_OK;
}

/* files that are in the exe (build.py's data/: voices, letters, certificates, and the modules themselves): read when drive A: has none
   of the name, so a file put there takes its place */
#include "ownfiles.h"
#define OWN_H 0x4000000000000000LL              /* such a file's handle: this and where it is */
static const uint8_t *OwnFile(const char *path, uint32_t *size) {
    char drv, t[600]; static const char here[] = "In MMBasic for Windows itself\r\n";
    if(Normal(path, &drv, t, sizeof(t)) || drv != 'A') return NULL;
    for(int i = 0; OwnFiles[i].path; i++) if(!strcasecmp(OwnFiles[i].path, t)) {
        if(!OwnFiles[i].id) { *size = sizeof(here) - 1; return (const uint8_t *)here; }
        return OsResource(OwnFiles[i].id, size);
    }
    return NULL;
}
static int OwnFolder(const char *path) {        /* a file to be made in the folder of one of these (A:/printer's settings): the folder is made first */
    char drv, t[600], os[1200], *n;
    if(Normal(path, &drv, t, sizeof(t)) || drv != 'A' || (n = strchr(t + 1, '/')) == NULL || strchr(n + 1, '/')) return 0;
    for(int i = 0; OwnFiles[i].path; i++) if(!strncasecmp(OwnFiles[i].path, t, n - t + 1)) {
        char f[300] = "A:"; *n = 0;
        return snprintf(f + 2, sizeof(f) - 2, "%s", t) < 290 && !Full(f, os) && !OsMkdir(os);
    }
    return 0;
}
FRESULT f_open(FIL *fp, const TCHAR *path, BYTE mode) {
    char os[1200]; int e, m = 0; int64_t h;
    fp->obj.fs = NULL;
    FRESULT r = Full(path, os);
    if(r) return r;
    if(path[0] == 0 || path[strlen(path) - 1] == '/' || path[strlen(path) - 1] == ':') return FR_INVALID_NAME;
    if(mode & FA_READ) m |= OSF_READ;
    if(mode & (FA_WRITE | FA_CREATE_ALWAYS | FA_CREATE_NEW | FA_OPEN_ALWAYS)) m |= OSF_WRITE;
    if(mode & FA_CREATE_NEW) m |= OSF_NEW;
    else if(mode & FA_CREATE_ALWAYS) m |= OSF_TRUNC;
    else if(mode & FA_OPEN_ALWAYS) m |= OSF_CREATE;
    h = OsFileOpen(os, m, &e);
    if(h == -1 && (m & OSF_WRITE) && Res(e) == FR_NO_PATH && OwnFolder(path)) h = OsFileOpen(os, m, &e);
    uint32_t own = 0;
    if(h == -1) {
        const uint8_t *o; r = Res(e);
        if((r != FR_NO_FILE && r != FR_NO_PATH) || m != OSF_READ || !(o = OwnFile(path, &own))) return r;
        h = OWN_H | (int64_t)(uintptr_t)o;
    }
    BYTE *b = fp->buf;
    memset(fp, 0, (char *)b - (char *)fp);
    HND(fp) = h;
    fp->flag = (mode & 0x3F) | FA_USED;
    fp->obj.fs = Mounted[0] ? Mounted[0] : (FATFS *)fp;
    fp->obj.objsize = h & OWN_H ? own : OsFileSize(h);
    fp->obj.sclust = 1;
    if((mode & FA_OPEN_APPEND) == FA_OPEN_APPEND) fp->fptr = fp->obj.objsize;
    return FR_OK;
}
#define CHECK(fp) if(!(fp) || !(fp)->obj.fs || !((fp)->flag & FA_USED)) return FR_INVALID_OBJECT; if((fp)->err) return (fp)->err
FRESULT f_close(FIL *fp) {
    if(!fp || !fp->obj.fs || !(fp->flag & FA_USED)) return FR_INVALID_OBJECT;
    if(!(HND(fp) & OWN_H)) OsFileClose(HND(fp));
    fp->obj.fs = NULL; fp->flag = 0;
    return FR_OK;
}
FRESULT f_read(FIL *fp, void *buff, UINT btr, UINT *br) {
    *br = 0;
    CHECK(fp);
    if(!(fp->flag & FA_READ)) return FR_DENIED;
    if(fp->fptr >= fp->obj.objsize) return FR_OK;
    int64_t n;
    if(HND(fp) & OWN_H) { n = fp->obj.objsize - fp->fptr; if(n > btr) n = btr; memcpy(buff, (const uint8_t *)(uintptr_t)(HND(fp) & ~OWN_H) + fp->fptr, n); }
    else if(btr >= sizeof(fp->buf)) n = OsFileRead(HND(fp), fp->fptr, buff, btr);
    else {                                      /* a few bytes: from the block they are in, kept (dir_sect: its number + 1; clust: the bytes there) */
        UINT got = 0;
        while(got < btr) {
            DWORD at = fp->fptr + got & (sizeof(fp->buf) - 1), k = (DWORD)((fp->fptr + got) / sizeof(fp->buf)) + 1;
            if(fp->dir_sect != k) {
                if((n = OsFileRead(HND(fp), (int64_t)(k - 1) * sizeof(fp->buf), fp->buf, sizeof(fp->buf))) < 0) { fp->dir_sect = 0; break; }
                fp->dir_sect = k; fp->clust = (DWORD)n;
            }
            if(at >= fp->clust) break;
            n = fp->clust - at; if(n > btr - got) n = btr - got;
            memcpy((BYTE *)buff + got, fp->buf + at, n); got += n;
        }
        n = got || fp->dir_sect ? got : -1;
    }
    if(n < 0) { fp->err = FR_DISK_ERR; return FR_DISK_ERR; }
    fp->fptr += n; *br = (UINT)n;
    return FR_OK;
}
FRESULT f_write(FIL *fp, const void *buff, UINT btw, UINT *bw) {
    *bw = 0;
    CHECK(fp);
    if(!(fp->flag & FA_WRITE)) return FR_DENIED;
    int64_t n = OsFileWrite(HND(fp), fp->fptr, buff, btw);
    fp->dir_sect = 0;
    if(n < 0) n = 0;                            /* (full: fewer written, no error, as FatFs) */
    fp->fptr += n; *bw = (UINT)n;
    if(fp->fptr > fp->obj.objsize) fp->obj.objsize = fp->fptr;
    return FR_OK;
}
FRESULT f_lseek(FIL *fp, FSIZE_t ofs) {
    CHECK(fp);
#if FF_USE_FASTSEEK
    if(ofs == CREATE_LINKMAP) return FR_OK;
#endif
    if(ofs > fp->obj.objsize) {
        if(!(fp->flag & FA_WRITE)) ofs = fp->obj.objsize;
        else { OsFileSeek(HND(fp), ofs); OsFileTruncate(HND(fp)); fp->obj.objsize = ofs; }
    }
    fp->fptr = ofs;
    return FR_OK;
}
FRESULT f_truncate(FIL *fp) {
    CHECK(fp);
    if(!(fp->flag & FA_WRITE)) return FR_DENIED;
    if(OsFileSeek(HND(fp), fp->fptr) < 0 || OsFileTruncate(HND(fp))) return FR_DISK_ERR;
    fp->dir_sect = 0;
    fp->obj.objsize = fp->fptr;
    return FR_OK;
}
FRESULT f_sync(FIL *fp) { CHECK(fp); return FR_OK; }    /* (Windows has it already; flushing the disk is slow) */

#define DIRH(dp) (*(void **)&(dp)->dir)
FRESULT f_opendir(DIR *dp, const TCHAR *path) {
    char os[1200]; int e;
    memset(dp, 0, sizeof(*dp));
    FRESULT r = Full(path, os);
    if(r) return r;
    void *d = OsDirOpen(os, &e);
    if(!d) return Res(e);
    DIRH(dp) = d;
    dp->obj.fs = Mounted[0] ? Mounted[0] : (FATFS *)dp;
    return FR_OK;
}
FRESULT f_closedir(DIR *dp) {
    if(!dp || !dp->obj.fs) return FR_INVALID_OBJECT;
    OsDirClose(DIRH(dp));
    dp->obj.fs = NULL;
    return FR_OK;
}
FRESULT f_readdir(DIR *dp, FILINFO *fno) {
    static OsStat st;
    if(!dp || !dp->obj.fs) return FR_INVALID_OBJECT;
    if(!fno) return FR_OK;
    do {                                        /* (MMBasic's own files are not listed: .mmbasic.settings and .mmbasic.flash) */
        if(OsDirNext(DIRH(dp), &st)) Info(&st, fno); else fno->fname[0] = 0;
    } while(!strncmp(fno->fname, ".mmbasic.", 9));
    return FR_OK;
}
static int Match(const char *p, const char *n) {         /* FatFs's: ? one letter, * any number, in either case */
    for(;; p++, n++) {
        while(*p == '*') {
            while(*p == '*') p++;
            if(!*p) return 1;
            for(; *n; n++) if(Match(p, n)) return 1;
            return Match(p, n);
        }
        if(!*p) return !*n;
        if(!*n) return 0;
        if(*p != '?' && toupper((unsigned char)*p) != toupper((unsigned char)*n)) return 0;
    }
}
FRESULT f_findnext(DIR *dp, FILINFO *fno) {
    FRESULT r;
    for(;;) {
        r = f_readdir(dp, fno);
        if(r != FR_OK || !fno->fname[0]) return r;
        if(Match(dp->pat, fno->fname)) return FR_OK;
    }
}
FRESULT f_findfirst(DIR *dp, FILINFO *fno, const TCHAR *path, const TCHAR *pattern) {
    FRESULT r = f_opendir(dp, path);
    fno->fname[0] = 0;
    if(r != FR_OK) return r;
    dp->pat = pattern;
    return f_findnext(dp, fno);
}
static FRESULT ParentCheck(const char *os) {             /* FatFs says NO_PATH when it is a folder on the way that is missing */
    char t[1200]; OsStat *s = malloc(sizeof(OsStat)); int e; char *q;
    strcpy(t, os);
    if((q = strrchr(t, '/')) == NULL || q <= t + 2) { free(s); return FR_OK; }
    *q = 0;
    e = OsFileStat(t, s);
    e = e || !s->dir;
    free(s);
    return e ? FR_NO_PATH : FR_OK;
}
FRESULT f_mkdir(const TCHAR *path) { char os[1200]; FRESULT r = Full(path, os); return r ? r : Res(OsMkdir(os)); }
FRESULT f_unlink(const TCHAR *path) {
    char os[1200], drv, t[600];
    FRESULT r = Full(path, os);
    if(r) return r;
    Normal(path, &drv, t, sizeof(t));
    if(!strcmp(t, "/")) return FR_INVALID_NAME;
    if(!strcasecmp(t, Cwd[drv - 'A'])) return FR_DENIED;  /* the current folder */
    return Res(OsRemove(os));
}
FRESULT f_rename(const TCHAR *a, const TCHAR *b) {
    char x[1200], y[1200], c[600];
    FRESULT r = Full(a, x);
    if(r) return r;
    if(b[0] && b[1] != ':') { sprintf(c, "%c:%s%s", a[1] == ':' ? a[0] : *Cur, b[0] == '/' ? "" : "", b); b = c; }   /* the drive is the old name's */
    if((r = Full(b, y)) != FR_OK) return r;
    if((r = ParentCheck(y)) != FR_OK) return r;
    return Res(OsRename(x, y));
}
FRESULT f_stat(const TCHAR *path, FILINFO *fno) {
    static OsStat st; FILINFO f; char os[1200], drv, t[600];
    FRESULT r = Full(path, os);
    if(r) return r;
    Normal(path, &drv, t, sizeof(t));
    if(!strcmp(t, "/")) return FR_INVALID_NAME;           /* (the root has no entry) */
    r = Res(OsFileStat(os, &st));
    uint32_t own; const char *n = strrchr(path, '/');
    if((r == FR_NO_FILE || r == FR_NO_PATH) && OwnFile(path, &own)) {
        memset(&f, 0, sizeof(f)); f.fsize = own; f.fattrib = AM_RDO; f.fdate = (2026 - 1980) << 9 | 12 << 5 | 30; strncpy(f.fname, n ? n + 1 : path, sizeof(f.fname) - 1);
        if(fno) *fno = f;
        return FR_OK;
    }
    if(r) return r == FR_NO_FILE || r == FR_NO_PATH ? (ParentCheck(os) ? FR_NO_PATH : FR_NO_FILE) : r;
    Info(&st, &f);
    if(fno) *fno = f;
    return FR_OK;
}
FRESULT f_chmod(const TCHAR *path, BYTE attr, BYTE mask) { char os[1200]; FRESULT r = Full(path, os); return r ? r : Res(OsChmod(os, attr, mask)); }
FRESULT f_utime(const TCHAR *path, const FILINFO *f) {
    char os[1200]; FRESULT r = Full(path, os);
    return r ? r : Res(OsUtime(os, 1980 + (f->fdate >> 9), f->fdate >> 5 & 15, f->fdate & 31, f->ftime >> 11, f->ftime >> 5 & 63, (f->ftime & 31) * 2));
}
FRESULT f_chdir(const TCHAR *path) {
    char os[1200], drv, t[600]; int e;
    FRESULT r = Full(path, os);
    if(r) return r;
    Normal(path, &drv, t, sizeof(t));
    void *d = OsDirOpen(os, &e);
    if(!d) return FR_NO_PATH;
    OsDirClose(d);
    if(!strcmp(t, "/")) *t = 0;
    if(strlen(t) >= sizeof(Cwd[0])) return FR_INVALID_NAME;
    /* each folder's name as the disk has it */
    char *slash = os + strlen(os);
    for(int o = strlen(t); o > 0; ) {
        OsStat st; char name[300]; int b = o;
        while(b > 0 && t[b - 1] != '/') b--;
        if(OsFileStat(os, &st) == 0 && FromUtf8(st.name, name, sizeof(name)) && (int)strlen(name) == o - b) memcpy(t + b, name, o - b);
        while(slash > os && *--slash != '/' && *slash != '\\');
        *slash = 0; o = b - 1;
    }
    strcpy(Cwd[drv - 'A'], t);
    return FR_OK;
}
FRESULT f_chdrive(const TCHAR *path) {
    char d = path[0] == '0' ? 'A' : path[0] == '1' ? 'C' : toupper((unsigned char)path[0]);
    if(path[1] != ':' || !isalpha((unsigned char)d)) return FR_INVALID_DRIVE;
    *Cur = d;
    return FR_OK;
}
FRESULT f_getcwd(TCHAR *buff, UINT len) {
    const char *c = Cwd[*Cur - 'A'];
    if(strlen(c) + 4 > len) return FR_NOT_ENOUGH_CORE;
    sprintf(buff, "%c:%s", *Cur, *c ? c : "/");
    return FR_OK;
}
FRESULT f_getfree(const TCHAR *path, DWORD *nclst, FATFS **fatfs) {
    char os[1200]; uint64_t fr, tot; int e; static FATFS none;
    FRESULT r = Full(path && *path ? path : "", os);
    if(r) return r;
    if((e = OsDiskFree(os, &fr, &tot)) != 0) return Res(e);
    FATFS *f = Mounted[path && path[0] == 'C'];
    if(!f) f = &none;
    f->csize = 64;                              /* 32 KB clusters, doubled until the numbers fit */
    while(tot / 512 / f->csize > 0x7FFFFFFF) f->csize *= 2;
    f->n_fatent = (DWORD)(tot / 512 / f->csize) + 2;
    f->free_clst = *nclst = (DWORD)(fr / 512 / f->csize);
    *fatfs = f;
    return FR_OK;
}
FRESULT f_getlabel(const TCHAR *path, TCHAR *label, DWORD *vsn) { (void)path; if(label) *label = 0; if(vsn) *vsn = 0; return FR_OK; }
FRESULT f_setlabel(const TCHAR *label) { (void)label; return FR_DENIED; }
FRESULT f_mkfs(const TCHAR *path, const MKFS_PARM *opt, void *work, UINT len) { (void)path; (void)opt; (void)work; (void)len; return FR_DENIED; }   /* never a PC's folder */
int f_putc(TCHAR c, FIL *fp) { UINT n; return f_write(fp, &c, 1, &n) == FR_OK && n == 1 ? 1 : EOF; }
int f_puts(const TCHAR *s, FIL *fp) { UINT n, l = strlen(s); return f_write(fp, s, l, &n) == FR_OK && n == l ? (int)n : EOF; }
TCHAR *f_gets(TCHAR *b, int len, FIL *fp) {
    int n = 0; UINT g; char c;
    while(n < len - 1 && f_read(fp, &c, 1, &g) == FR_OK && g == 1) { if(c == '\r') continue; b[n++] = c; if(c == '\n') break; }
    b[n] = 0;
    return n ? b : NULL;
}
int WinDriveThere(int d) { d = toupper(d); return d == 'A' || d == 'B' || (PicoFlavour() && (d == 'C' || d == PicoCLetter())) || OsDriveThere(d); }
void FatReset(void) { *Cur = 'A'; memset(Cwd, 0, sizeof(Cwd)); }
int FatExists(const char *p) { FILINFO f; FRESULT r = f_stat(p, &f); return r != FR_OK ? 0 : f.fattrib & AM_DIR ? 2 : 1; }
int pattern_matching(const TCHAR *pat, const TCHAR *nam, int skip, int inf) {      /* (ff.c's) */
    while(skip--) if(!*nam++) return 0;
    if(!inf) return Match(pat, nam);
    for(;; nam++) { if(Match(pat, nam)) return 1; if(!*nam) return 0; }
}
