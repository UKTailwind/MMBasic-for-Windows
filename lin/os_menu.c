/* mmbasic -menu: MMBasic in the desktop's menu, with its icon, for this user only; -nomenu takes it out again. Nothing is done unless it is asked for.
   Two files in ~/.local/share, which every desktop looks at (freedesktop.org's rules): the entry names this program's file where it is now */
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "os.h"
static void Folders(const char *p) {            /* the folders on the way to a file */
    char b[PATH_MAX]; snprintf(b, sizeof(b), "%s", p);
    for(char *q = b + 1; (q = strchr(q, '/')) != NULL; q++) { *q = 0; mkdir(b, 0755); *q = '/'; }
}
static int Write(const char *p, const void *d, size_t n) {
    Folders(p);
    FILE *f = fopen(p, "we"); int ok = f && fwrite(d, 1, n, f) == n;
    if(f && fclose(f)) ok = 0;
    if(!ok) printf("%s cannot be written: %s\n", p, strerror(errno));
    return ok;
}
int OsMenu(void) {
    int in = OsOptionText("menu") != NULL, out = OsOptionText("nomenu") != NULL;
    const char *u = getenv("HOME"), *x = getenv("XDG_DATA_HOME"); char d[PATH_MAX - 100], entry[PATH_MAX], icon[PATH_MAX], me[PATH_MAX], quoted[2 * PATH_MAX], t[3 * PATH_MAX]; uint32_t size; int n, k = 0;
    if(!in && !out) return 0;
    if(x && *x == '/') snprintf(d, sizeof(d), "%s", x); else if(u && *u) snprintf(d, sizeof(d), "%s/.local/share", u); else { printf("There is no home folder (HOME is not set).\n"); return 1; }
    snprintf(entry, sizeof(entry), "%s/applications/mmbasic.desktop", d); snprintf(icon, sizeof(icon), "%s/icons/hicolor/256x256/apps/mmbasic.png", d);
    if(out) { printf(unlink(entry) ? "MMBasic was not in the menu.\n" : "MMBasic is no longer in the menu.\n"); unlink(icon); return 1; }
    if((n = readlink("/proc/self/exe", me, sizeof(me) - 1)) <= 0) { printf("Linux does not say where this program is.\n"); return 1; }
    me[n] = 0;
    for(const char *s = me; *s; s++) {          /* in quotes, as an entry has it: \\ for the quotes' own characters (the \ itself doubled once more, as in any value), %% for % */
        if(*s == '\\') { memcpy(quoted + k, "\\\\\\\\", 4); k += 4; continue; }
        if(*s == '"' || *s == '`' || *s == '$') { memcpy(quoted + k, "\\\\", 2); k += 2; }
        if(*s == '%') quoted[k++] = '%';
        quoted[k++] = *s;
    }
    quoted[k] = 0;
    n = snprintf(t, sizeof(t), "[Desktop Entry]\nType=Application\nName=MMBasic\nGenericName=BASIC\nComment=Write and run BASIC programs, as on a Colour Maximite 2\nExec=\"%s\" %%f\nIcon=%s\n"
        "Terminal=false\nCategories=Development;Education;\nKeywords=basic;maximite;program;\nStartupWMClass=MMBasic\n", quoted, icon);
    const uint8_t *png = OsResource(2, &size);
    if(Write(icon, png, size) && Write(entry, t, n)) printf("MMBasic is in the menu now, under Programming. It starts %s:\nif you move that file, do this again. To take MMBasic out of the menu: mmbasic -nomenu\n", me);
    return 1;
}
