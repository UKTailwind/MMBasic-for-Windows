/* Linux: files, for win/fat.c. Paths are UTF-8, as Linux has them. A CMM2's names are the same in capitals or not, and Linux's are not: a name that
   is not there as it was given is looked for in its folder without regard to that (Real).
   The attributes: a file is read-only when its owner may not write to it, hidden when its name begins with a dot; hidden, system and
   archive as a program sets them are kept in the file's extended attribute user.DOSATTRIB, which Samba and Wine use for the same. */
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/syscall.h>
#include <sys/xattr.h>
#include "os.h"
#include "lin.h"
#define WP 1300

static int Err(int e) {
    switch(e) {
        case 0: return OSE_OK;
        case ENOENT: return OSE_NOFILE;
        case ENOTDIR: case ELOOP: return OSE_NOPATH;
        case EEXIST: return OSE_EXISTS;
        case EACCES: case EPERM: case EROFS: case ENOTEMPTY: case EBUSY: case ETXTBSY: case EISDIR: return OSE_DENIED;
        case ENAMETOOLONG: case EINVAL: case EILSEQ: return OSE_NAME;
        case ENOSPC: case EDQUOT: case EFBIG: return OSE_FULL;
        case ENODEV: case ENXIO: case ENOMEDIUM: return OSE_NOTREADY;
    }
    return OSE_OTHER;
}
/* the name as the disk has it. 0: all of it is there; OSE_NOFILE: all but its last part (that is left as it was given); OSE_NOPATH: a folder on the way is not */
static int Real(const char *path, char *out) {
    struct stat st; size_t o = 0; const char *p = path;
    if(strlen(path) >= WP - 260) { *out = 0; return OSE_NAME; }
    if(!lstat(path, &st)) { strcpy(out, path); return 0; }
    if(errno == EACCES) { strcpy(out, path); return OSE_DENIED; }
    *out = 0;
    while(*p) {
        while(*p == '/') p++;
        if(!*p) break;
        const char *e = strchrnul(p, '/'); size_t n = e - p, at = o;
        int last = !e[strspn(e, "/")];
        out[o++] = '/'; memcpy(out + o, p, n); out[o + n] = 0;
        if(lstat(out, &st)) {
            char best[256] = ""; DIR *d; struct dirent *f;
            out[at] = 0;
            if((d = opendir(at ? out : "/")) != NULL) {
                while((f = readdir(d)) != NULL) if(strlen(f->d_name) == n && !strncasecmp(f->d_name, p, n) && (!*best || strcmp(f->d_name, best) < 0)) strcpy(best, f->d_name);
                closedir(d);
            }
            out[at] = '/';
            if(!*best) { if(!last) return OSE_NOPATH; memcpy(out + o, p, n); out[o + n] = 0; return OSE_NOFILE; }
            strcpy(out + o, best); n = strlen(best);
        }
        o += n; p = e;
    }
    if(!o) strcpy(out, "/");
    return 0;
}
int OsRealName(const char *path, char *out) { char w[WP]; int r = Real(path, w); if(r && r != OSE_NOFILE) return -1; strcpy(out, w); return 0; }
static int IsDir(const char *p) { struct stat st; return !stat(p, &st) && S_ISDIR(st.st_mode); }

static int Dos(const char *p, int f) {          /* FatFs's bits that are kept with the file; without any: archive, as a new file has */
    char t[32]; ssize_t n = f >= 0 ? fgetxattr(f, "user.DOSATTRIB", t, sizeof(t) - 1) : lgetxattr(p, "user.DOSATTRIB", t, sizeof(t) - 1);
    if(n <= 2 || n >= (ssize_t)sizeof(t)) return -1;
    t[n] = 0;
    return t[0] == '0' && t[1] == 'x' ? (int)strtoul(t, NULL, 16) & 0x26 : -1;
}
static void DosPut(const char *p, int f, int v) {
    char t[16]; int n = sprintf(t, "0x%x", v);
    if(f >= 0) fsetxattr(f, "user.DOSATTRIB", t, n, 0); else setxattr(p, "user.DOSATTRIB", t, n, 0);
}

int64_t OsFileOpen(const char *path, int mode, int *err) {
    char w[WP]; int f, a, r = Real(path, w), fl = O_CLOEXEC | O_NONBLOCK | O_NOCTTY | (mode & OSF_WRITE ? mode & OSF_READ ? O_RDWR : O_WRONLY : O_RDONLY); struct stat st;
    if(r && r != OSE_NOFILE) { *err = r; return -1; }
    if(!r && !stat(w, &st)) {
        if(mode & OSF_NEW) { *err = OSE_EXISTS; return -1; }
        if(S_ISDIR(st.st_mode)) { *err = mode & (OSF_CREATE | OSF_TRUNC) ? OSE_DENIED : OSE_NOFILE; return -1; }       /* (the FAT file system has no such file) */
        if((mode & OSF_WRITE) && !(st.st_mode & S_IWUSR)) { *err = OSE_DENIED; return -1; }                            /* (read-only, also to root) */
    }
    if(mode & OSF_NEW) fl |= O_CREAT | O_EXCL; else if(mode & OSF_TRUNC) fl |= O_CREAT | O_TRUNC; else if(mode & OSF_CREATE) fl |= O_CREAT;
    f = open(w, fl, 0666);
    *err = f < 0 ? Err(errno) : OSE_OK;
    if(f < 0) return -1;
    if((mode & OSF_WRITE) && (a = Dos(NULL, f)) >= 0 && !(a & 0x20)) DosPut(NULL, f, a | 0x20);
    return f;
}
void OsFileClose(int64_t h) { close((int)h); }
int64_t OsFileRead(int64_t h, int64_t at, void *b, uint32_t n) {
    uint32_t g = 0;
    while(g < n) { ssize_t k = pread((int)h, (char *)b + g, n - g, at + g); if(k > 0) g += k; else if(k == 0) break; else if(errno != EINTR) return g ? (int64_t)g : -1; }
    return g;
}
int64_t OsFileWrite(int64_t h, int64_t at, const void *b, uint32_t n) {
    uint32_t g = 0;
    while(g < n) { ssize_t k = pwrite((int)h, (const char *)b + g, n - g, at + g); if(k > 0) g += k; else if(k == 0) break; else if(errno != EINTR) return g ? (int64_t)g : -1; }
    return g;
}
int64_t OsFileSeek(int64_t h, int64_t p) { return lseek((int)h, p, SEEK_SET); }
int64_t OsFileSize(int64_t h) { struct stat st; return fstat((int)h, &st) ? -1 : st.st_size; }
int OsFileTruncate(int64_t h) { return ftruncate((int)h, lseek((int)h, 0, SEEK_CUR)) ? Err(errno) : OSE_OK; }
int OsFileFlush(int64_t h) { return fsync((int)h) ? Err(errno) : OSE_OK; }

static void Fill(OsStat *st, const char *path, const char *name, const struct stat *s) {
    struct tm t; time_t m = s->st_mtime; int a = Dos(path, -1);
    memset(st, 0, sizeof(*st));
    snprintf(st->name, sizeof(st->name), "%s", name);
    st->dir = S_ISDIR(s->st_mode); st->size = st->dir ? 0 : s->st_size;
    st->readonly = !(s->st_mode & S_IWUSR); st->hidden = a >= 0 && a & 2 ? 1 : *name == '.' && name[1] && strcmp(name, "..");
    st->system = a >= 0 && a & 4; st->archive = a >= 0 ? a >> 5 & 1 : !st->dir;
    if(localtime_r(&m, &t)) { st->y = t.tm_year + 1900; st->mo = t.tm_mon + 1; st->d = t.tm_mday; st->h = t.tm_hour; st->mi = t.tm_min; st->s = t.tm_sec; }
}
int OsFileStat(const char *path, OsStat *st) {
    char w[WP]; struct stat s; int r = Real(path, w);
    if(r) return r;
    if(stat(w, &s) && lstat(w, &s)) return Err(errno);
    size_t n = strlen(w);
    while(n > 1 && w[n - 1] == '/') w[--n] = 0;
    Fill(st, w, strrchr(w, '/') + 1, &s);
    return OSE_OK;
}
/* a folder's list is read at once and the folder let go: DIR$ often stops before the end. In the names' order, as Windows gives it */
typedef struct { char **f; int n, room, at; char path[WP]; } Dir;
void OsDirClose(void *v) { Dir *d = v; for(int i = 0; i < d->n; i++) free(d->f[i]); free(d->f); free(d); }
static int Before(const void *a, const void *b) { const char *x = *(char *const *)a, *y = *(char *const *)b; int c = strcasecmp(x, y); return c ? c : strcmp(x, y); }
void *OsDirOpen(const char *path, int *err) {
    char w[WP]; Dir *d; DIR *h; struct dirent *f;
    if(Real(path, w) || !IsDir(w)) { *err = OSE_NOPATH; return NULL; }
    if((h = opendir(w)) == NULL) { *err = Err(errno); return NULL; }
    d = calloc(1, sizeof(Dir)); strcpy(d->path, w);
    while((f = readdir(h)) != NULL) {
        if(!strcmp(f->d_name, ".") || !strcmp(f->d_name, "..")) continue;
        if(d->n == d->room) {
            void *p = realloc(d->f, (d->room = d->room ? d->room * 2 : 64) * sizeof(char *));
            if(!p) break;
            d->f = p;
        }
        d->f[d->n++] = strdup(f->d_name);
    }
    closedir(h);
    if(d->n) qsort(d->f, d->n, sizeof(char *), Before);
    *err = OSE_OK;
    return d;
}
int OsDirNext(void *v, OsStat *st) {
    Dir *d = v; char w[WP + 260]; struct stat s;
    while(d->at < d->n) {
        const char *f = d->f[d->at++];
        snprintf(w, sizeof(w), "%s/%s", d->path[1] ? d->path : "", f);
        if(stat(w, &s) && lstat(w, &s)) continue;           /* (gone meanwhile) */
        Fill(st, w, f, &s);
        return 1;
    }
    return 0;
}
int OsMkdir(const char *p) { char w[WP]; int r = Real(p, w); return !r ? OSE_EXISTS : r != OSE_NOFILE ? r : mkdir(w, 0777) ? Err(errno) : OSE_OK; }
int OsRemove(const char *p) {
    char w[WP]; struct stat s; int r = Real(p, w);
    if(r) return r;
    if(lstat(w, &s)) return Err(errno);
    if(!S_ISLNK(s.st_mode) && !(s.st_mode & S_IWUSR)) return OSE_DENIED;
    return (S_ISDIR(s.st_mode) ? rmdir(w) : unlink(w)) ? Err(errno) : OSE_OK;
}
static int Copy(const char *a, const char *b) {             /* to another disk */
    int i = open(a, O_RDONLY | O_CLOEXEC), o, e = 0; ssize_t n = 0, k; struct stat s; char *t;
    if(i < 0) return Err(errno);
    if(fstat(i, &s) || !S_ISREG(s.st_mode)) { close(i); return OSE_DENIED; }
    if((o = open(b, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, s.st_mode & 0777)) < 0) { e = Err(errno); close(i); return e; }
    t = malloc(1 << 20);
    while(!e && (n = read(i, t, 1 << 20)) > 0) for(ssize_t at = 0; at < n; at += k) if((k = write(o, t + at, n - at)) < 0) { e = Err(errno); break; }
    if(n < 0) e = OSE_OTHER;
    struct timespec tm[2] = {s.st_atim, s.st_mtim}; futimens(o, tm);
    free(t); close(i);
    if(close(o) && !e) e = Err(errno);
    if(e) unlink(b); else if(unlink(a)) { e = Err(errno); unlink(b); }
    return e;
}
int OsRename(const char *a, const char *b) {
    char x[WP], y[WP]; struct stat s, t; int r = Real(a, x);
    if(r) return r;
    r = Real(b, y);
    if(r && r != OSE_NOFILE) return r;
    if(!r) {
        if(lstat(x, &s) || lstat(y, &t) || s.st_dev != t.st_dev || s.st_ino != t.st_ino) return OSE_EXISTS;
        size_t n = strlen(b), m = strlen(y);                /* the same file: its name in other letters */
        const char *l = strrchr(b, '/'); char *k = strrchr(y, '/');
        if(!l || !k || n - (l - b) != m - (k - y)) return OSE_OK;
        strcpy(k, l);
        return !strcmp(x, y) ? OSE_OK : rename(x, y) ? Err(errno) : OSE_OK;
    }
    if(!syscall(SYS_renameat2, AT_FDCWD, x, AT_FDCWD, y, 1)) return OSE_OK;        /* (1: never over another that has come meanwhile) */
    if(errno == EXDEV) return Copy(x, y);
    if(errno != EINVAL && errno != ENOSYS) return Err(errno);
    return rename(x, y) ? Err(errno) : OSE_OK;
}
int OsChmod(const char *p, int attr, int mask) {            /* 1 read-only, 2 hidden, 4 system, 32 archive */
    char w[WP]; struct stat s; int r = Real(p, w), a;
    if(r) return r;
    if(stat(w, &s)) return Err(errno);
    if(mask & 0x26) {
        if((a = Dos(w, -1)) < 0) a = S_ISDIR(s.st_mode) ? 0 : 0x20;
        r = (a & ~mask) | (attr & mask & 0x26);
        if(r != a) { if(!(s.st_mode & S_IWUSR)) chmod(w, s.st_mode | S_IWUSR); DosPut(w, -1, r); if(!(s.st_mode & S_IWUSR)) chmod(w, s.st_mode); }
    }
    if(mask & 1) return chmod(w, attr & 1 ? s.st_mode & ~0222 : s.st_mode | S_IWUSR) ? Err(errno) : OSE_OK;
    return OSE_OK;
}
int OsUtime(const char *p, int y, int mo, int d, int h, int mi, int s) {
    char w[WP]; struct tm t = {0}; struct timespec u[2]; int r = Real(p, w);
    if(r) return r;
    t.tm_year = y - 1900; t.tm_mon = mo - 1; t.tm_mday = d; t.tm_hour = h; t.tm_min = mi; t.tm_sec = s; t.tm_isdst = -1;
    u[1].tv_sec = mktime(&t); u[1].tv_nsec = 0; u[0].tv_sec = 0; u[0].tv_nsec = UTIME_OMIT;
    return utimensat(AT_FDCWD, w, u, 0) ? Err(errno) : OSE_OK;
}
int OsSame(const char *a, const char *b) {
    char x[WP], y[WP]; struct stat s, t;
    return !Real(a, x) && !Real(b, y) && !stat(x, &s) && !stat(y, &t) && s.st_dev == t.st_dev && s.st_ino == t.st_ino;
}
int OsDiskFree(const char *p, uint64_t *fr, uint64_t *tot) {
    char w[WP]; struct statvfs v; int r = Real(p, w);
    if(r) return r;
    if(statvfs(w, &v)) return Err(errno);
    *fr = (uint64_t)v.f_bavail * v.f_frsize; *tot = (uint64_t)v.f_blocks * v.f_frsize;
    return OSE_OK;
}

/* ---- the drives ---- A: is the folder MMBasic in Documents; C: is all of this computer, from its root folder; D: and on are the USB sticks and
   disks that the desktop has mounted (/media/you, /run/media/you), each with its letter for as long as MMBasic runs */
static void Documents(char *d, int n) {
    const char *u = getenv("HOME"), *c = getenv("XDG_CONFIG_HOME"); char l[600], p[WP]; FILE *f;
    if(!u || !*u) OsFatal("There is no home folder (HOME is not set).");
    snprintf(d, n, "%s/Documents", u);
    if(c && *c) snprintf(p, sizeof(p), "%s/user-dirs.dirs", c); else snprintf(p, sizeof(p), "%s/.config/user-dirs.dirs", u);
    if((f = fopen(p, "re")) == NULL) return;
    while(fgets(l, sizeof(l), f)) if(!strncmp(l, "XDG_DOCUMENTS_DIR=\"", 19)) {       /* its name in this computer's language */
        char *v = l + 19; v[strcspn(v, "\"\r\n")] = 0;
        if(!strncmp(v, "$HOME", 5)) snprintf(d, n, "%s%s", u, v + 5); else if(*v == '/') snprintf(d, n, "%s", v);
    }
    fclose(f);
    n = strlen(d); if(n > 1 && d[n - 1] == '/') d[n - 1] = 0;
}
const char *OsHomeDir(void) {                   /* -home folder, or Documents/MMBasic */
    static char home[1100]; const char *o = OsOptionText("home"); char t[PATH_MAX];
    if(*home) return home;
    if(o && *o) { mkdir(o, 0777); snprintf(home, 1000, "%.999s", realpath(o, t) ? t : o); }
    else {
        Documents(home, 1000); mkdir(home, 0755); strcat(home, "/MMBasic");
        const char *u = getenv("HOME"); struct stat b;      /* the download has its programs in Documents/MMBasic, whatever that folder is called in this computer's language */
        if(stat(home, &b) && u && snprintf(t, sizeof(t), "%s/Documents/MMBasic", u) < 1000 && !stat(t, &b) && S_ISDIR(b.st_mode)) strcpy(home, t);
        mkdir(home, 0777);
    }
    return home;
}
#define DRIVES 22                               /* D: to Y: */
static char Mount[DRIVES][400];
static void Mounts(void) {
    static time_t looked; time_t now = time(NULL); const char *u = getenv("USER"); char p[2][300];
    if(now == looked) return;
    looked = now;
    if(!u || !*u) u = "?";
    snprintf(p[0], sizeof(p[0]), "/media/%.200s", u); snprintf(p[1], sizeof(p[1]), "/run/media/%.200s", u);
    for(int i = 0; i < DRIVES; i++) if(Mount[i][0] && !IsDir(Mount[i])) Mount[i][0] = 0;
    for(int k = 0; k < 2; k++) {
        struct dirent **l; struct stat a, b; int n = scandir(p[k], &l, NULL, alphasort), i;
        if(n < 0) continue;
        if(stat(p[k], &a)) a.st_dev = 0;
        for(int j = 0; j < n; j++) {
            char m[600]; if(snprintf(m, sizeof(m), "%s/%s", p[k], l[j]->d_name) < 0) *m = 0;
            if(l[j]->d_name[0] != '.' && strlen(m) < sizeof(Mount[0]) && !stat(m, &b) && S_ISDIR(b.st_mode) && b.st_dev != a.st_dev) {
                for(i = 0; i < DRIVES && strcmp(Mount[i], m); i++) {}
                if(i == DRIVES) { for(i = 0; i < DRIVES && Mount[i][0]; i++) {} if(i < DRIVES) strcpy(Mount[i], m); }
            }
            free(l[j]);
        }
        free(l);
    }
}
const char *OsDriveRoot(int letter) {           /* the folder it stands for, "" for all; NULL: no such drive */
    if(letter == 'C') return "";
    if(letter < 'D' || letter >= 'D' + DRIVES) return NULL;
    Mounts();
    return Mount[letter - 'D'][0] ? Mount[letter - 'D'] : NULL;
}
int OsDriveThere(int letter) { return OsDriveRoot(letter) != NULL; }
int OsDriveOf(const char *path, const char **rest) {        /* the drive that a path of Linux's is on */
    Mounts();
    for(int i = 0; i < DRIVES; i++) { size_t n = strlen(Mount[i]); if(n && !strncmp(path, Mount[i], n) && (path[n] == '/' || !path[n])) { *rest = path + n; return 'D' + i; } }
    *rest = path;
    return 'C';
}
