/* Files, for win/fat.c: Windows' own calls, on UTF-8 paths. */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <shlobj.h>
#include <stdio.h>
#include <stdlib.h>
#include "os.h"

static int Err(DWORD e) {
    switch(e) {
        case ERROR_SUCCESS: return OSE_OK;
        case ERROR_FILE_NOT_FOUND: return OSE_NOFILE;
        case ERROR_PATH_NOT_FOUND: case ERROR_BAD_NETPATH: case ERROR_BAD_NET_NAME: case ERROR_DIRECTORY: return OSE_NOPATH;
        case ERROR_FILE_EXISTS: case ERROR_ALREADY_EXISTS: return OSE_EXISTS;
        case ERROR_ACCESS_DENIED: case ERROR_SHARING_VIOLATION: case ERROR_LOCK_VIOLATION: case ERROR_DIR_NOT_EMPTY:
        case ERROR_CURRENT_DIRECTORY: case ERROR_WRITE_PROTECT: return OSE_DENIED;
        case ERROR_INVALID_NAME: case ERROR_FILENAME_EXCED_RANGE: case ERROR_BAD_PATHNAME: return OSE_NAME;
        case ERROR_DISK_FULL: case ERROR_HANDLE_DISK_FULL: return OSE_FULL;
        case ERROR_NOT_READY: case ERROR_INVALID_DRIVE: return OSE_NOTREADY;
    }
    return OSE_OTHER;
}
#define WP 1200
static WCHAR *W(const char *p, WCHAR *w) {
    if(!MultiByteToWideChar(CP_UTF8, 0, p, -1, w, WP)) w[0] = 0;
    for(WCHAR *q = w; *q; q++) if(*q == '/') *q = '\\';
    return w;
}
int64_t OsFileOpen(const char *path, int mode, int *err) {
    WCHAR w[WP];
    DWORD acc = (mode & OSF_READ ? GENERIC_READ : 0) | (mode & OSF_WRITE ? GENERIC_WRITE : 0), how;
    if(mode & OSF_NEW) how = CREATE_NEW;
    else if(mode & OSF_TRUNC) how = CREATE_ALWAYS;
    else how = mode & OSF_CREATE ? OPEN_ALWAYS : OPEN_EXISTING;
    HANDLE h = CreateFileW(W(path, w), acc, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE /* (KILL and RENAME of an open file, as FatFs allows) */, NULL, how, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD e = h == INVALID_HANDLE_VALUE ? GetLastError() : 0;
    *err = Err(e);
    if(e == ERROR_ACCESS_DENIED) {              /* a folder: the FAT file system has no such file */
        DWORD a = GetFileAttributesW(w);
        if(a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY)) *err = how == OPEN_EXISTING ? OSE_NOFILE : how == CREATE_NEW ? OSE_EXISTS : OSE_DENIED;
    }
    return h == INVALID_HANDLE_VALUE ? -1 : (int64_t)(intptr_t)h;
}
#define H(h) ((HANDLE)(intptr_t)(h))
void OsFileClose(int64_t h) { CloseHandle(H(h)); }
int64_t OsFileRead(int64_t h, int64_t p, void *b, uint32_t n) {
    DWORD g = 0; OVERLAPPED o = {.Offset = (DWORD)p, .OffsetHigh = (DWORD)(p >> 32)};
    return ReadFile(H(h), b, n, &g, &o) || GetLastError() == ERROR_HANDLE_EOF ? (int64_t)g : -1;
}
int64_t OsFileWrite(int64_t h, int64_t p, const void *b, uint32_t n) { DWORD g; OVERLAPPED o = {.Offset = (DWORD)p, .OffsetHigh = (DWORD)(p >> 32)}; return WriteFile(H(h), b, n, &g, &o) ? (int64_t)g : -1; }
int64_t OsFileSeek(int64_t h, int64_t p) { LARGE_INTEGER a, r; a.QuadPart = p; return SetFilePointerEx(H(h), a, &r, FILE_BEGIN) ? r.QuadPart : -1; }
int64_t OsFileSize(int64_t h) { LARGE_INTEGER a; return GetFileSizeEx(H(h), &a) ? a.QuadPart : -1; }
int OsFileTruncate(int64_t h) { return SetEndOfFile(H(h)) ? OSE_OK : Err(GetLastError()); }
int OsFileFlush(int64_t h) { return FlushFileBuffers(H(h)) ? OSE_OK : Err(GetLastError()); }

static void Fill(OsStat *st, DWORD a, FILETIME *t, uint64_t size, const WCHAR *name) {
    FILETIME l; SYSTEMTIME s;
    memset(st, 0, sizeof(*st));
    if(name) WideCharToMultiByte(CP_UTF8, 0, name, -1, st->name, sizeof(st->name), NULL, NULL);
    st->size = a & FILE_ATTRIBUTE_DIRECTORY ? 0 : size;
    st->dir = !!(a & FILE_ATTRIBUTE_DIRECTORY); st->readonly = !!(a & FILE_ATTRIBUTE_READONLY); st->hidden = !!(a & FILE_ATTRIBUTE_HIDDEN);
    st->system = !!(a & FILE_ATTRIBUTE_SYSTEM); st->archive = !!(a & FILE_ATTRIBUTE_ARCHIVE);
    SYSTEMTIME u;
    if(FileTimeToSystemTime(t, &u) && SystemTimeToTzSpecificLocalTime(NULL, &u, &s)) {
        st->y = s.wYear; st->mo = s.wMonth; st->d = s.wDay; st->h = s.wHour; st->mi = s.wMinute; st->s = s.wSecond;
    }
    (void)l;
}
int OsFileStat(const char *path, OsStat *st) {
    WCHAR w[WP], full[WP]; WIN32_FILE_ATTRIBUTE_DATA d; WIN32_FIND_DATAW f; HANDLE h;
    if(!GetFileAttributesExW(W(path, w), GetFileExInfoStandard, &d)) return Err(GetLastError());
    int n = lstrlenW(w);
    while(n > 3 && w[n - 1] == '\\') w[--n] = 0;
    (void)full;
    if((h = FindFirstFileW(w, &f)) != INVALID_HANDLE_VALUE) FindClose(h); else f.cFileName[0] = 0;   /* (the name as it is on the disk) */
    Fill(st, d.dwFileAttributes, &d.ftLastWriteTime, (uint64_t)d.nFileSizeHigh << 32 | d.nFileSizeLow, f.cFileName);
    return OSE_OK;
}
/* a folder's list is read at once and the folder let go: DIR$ often stops before the end, and Wine does not delete or rename a folder that is being read */
typedef struct { WIN32_FIND_DATAW *f; int n, room, at; } Dir;
void OsDirClose(void *v) { Dir *d = v; free(d->f); free(d); }
void *OsDirOpen(const char *path, int *err) {
    WCHAR w[WP + 4]; Dir *d; HANDLE h; WIN32_FIND_DATAW f;
    DWORD a = GetFileAttributesW(W(path, w));
    if(a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_DIRECTORY)) { *err = OSE_NOPATH; return NULL; }
    int n = lstrlenW(w);
    if(n && w[n - 1] != '\\') w[n++] = '\\';
    w[n++] = '*'; w[n] = 0;
    h = FindFirstFileExW(w, FindExInfoBasic, &f, FindExSearchNameMatch, NULL, FIND_FIRST_EX_LARGE_FETCH);
    if(h == INVALID_HANDLE_VALUE) {
        DWORD e = GetLastError();
        if(e != ERROR_FILE_NOT_FOUND) { *err = Err(e); return NULL; }   /* (an empty root has not even "." in it) */
    }
    d = calloc(1, sizeof(Dir));
    if(h != INVALID_HANDLE_VALUE) {
        do {
            if(!lstrcmpW(f.cFileName, L".") || !lstrcmpW(f.cFileName, L"..")) continue;
            if(d->n == d->room) {
                void *p = realloc(d->f, (d->room = d->room ? d->room * 2 : 64) * sizeof(f));
                if(!p) break;
                d->f = p;
            }
            d->f[d->n++] = f;
        } while(FindNextFileW(h, &f));
        FindClose(h);
    }
    *err = OSE_OK;
    return d;
}
int OsDirNext(void *v, OsStat *st) {
    Dir *d = v;
    if(d->at == d->n) return 0;
    WIN32_FIND_DATAW *f = &d->f[d->at++];
    Fill(st, f->dwFileAttributes, &f->ftLastWriteTime, (uint64_t)f->nFileSizeHigh << 32 | f->nFileSizeLow, f->cFileName);
    return 1;
}
int OsMkdir(const char *p) { WCHAR w[WP]; return CreateDirectoryW(W(p, w), NULL) ? OSE_OK : Err(GetLastError()); }
int OsRemove(const char *p) {
    WCHAR w[WP]; DWORD a = GetFileAttributesW(W(p, w));
    if(a == INVALID_FILE_ATTRIBUTES) return Err(GetLastError());
    return (a & FILE_ATTRIBUTE_DIRECTORY ? RemoveDirectoryW(w) : DeleteFileW(w)) ? OSE_OK : Err(GetLastError());
}
int OsRename(const char *a, const char *b) { WCHAR x[WP], y[WP]; return MoveFileExW(W(a, x), W(b, y), MOVEFILE_COPY_ALLOWED) ? OSE_OK : Err(GetLastError()); }
int OsChmod(const char *p, int attr, int mask) {
    WCHAR w[WP]; DWORD a = GetFileAttributesW(W(p, w));
    static const struct { int f; DWORD w; } m[] = {{1, FILE_ATTRIBUTE_READONLY}, {2, FILE_ATTRIBUTE_HIDDEN}, {4, FILE_ATTRIBUTE_SYSTEM}, {32, FILE_ATTRIBUTE_ARCHIVE}};
    if(a == INVALID_FILE_ATTRIBUTES) return Err(GetLastError());
    for(int i = 0; i < 4; i++) if(mask & m[i].f) a = attr & m[i].f ? a | m[i].w : a & ~m[i].w;
    return SetFileAttributesW(w, a & 0x27 ? a & 0x27 : FILE_ATTRIBUTE_NORMAL) ? OSE_OK : Err(GetLastError());
}
int OsUtime(const char *p, int y, int mo, int d, int h, int mi, int s) {
    WCHAR w[WP]; SYSTEMTIME l = {0}, u; FILETIME t; int ok;
    l.wYear = y; l.wMonth = mo; l.wDay = d; l.wHour = h; l.wMinute = mi; l.wSecond = s;
    if(!TzSpecificLocalTimeToSystemTime(NULL, &l, &u) || !SystemTimeToFileTime(&u, &t)) return OSE_OTHER;
    HANDLE f = CreateFileW(W(p, w), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if(f == INVALID_HANDLE_VALUE) return Err(GetLastError());
    ok = SetFileTime(f, NULL, NULL, &t);
    CloseHandle(f);
    return ok ? OSE_OK : OSE_OTHER;
}
int OsDiskFree(const char *p, uint64_t *fr, uint64_t *tot) {
    WCHAR w[WP]; ULARGE_INTEGER a, b, c;
    if(!GetDiskFreeSpaceExW(W(p, w), &a, &b, &c)) return Err(GetLastError());
    *fr = a.QuadPart; *tot = b.QuadPart;
    return OSE_OK;
}
const char *OsHomeDir(void) {                   /* -home folder, or Documents\MMBasic */
    static char home[1100]; PWSTR doc; WCHAR w[WP], in[WP];
    if(*home) return home;
    const char *o = OsOptionText("home");
    if(o && *o) {
        GetFullPathNameW(W(o, in), WP, w, NULL);
        WideCharToMultiByte(CP_UTF8, 0, w, -1, home, 1000, NULL, NULL);
    } else {
        if(SHGetKnownFolderPath(&FOLDERID_Documents, 0, NULL, &doc) != S_OK) OsFatal("Windows gives no Documents folder.");
        WideCharToMultiByte(CP_UTF8, 0, doc, -1, home, 1000, NULL, NULL);
        CoTaskMemFree(doc);
        strcat(home, "\\MMBasic");
    }
    for(char *q = home; *q; q++) if(*q == '\\') *q = '/';
    OsMkdir(home);
    return home;
}
/* by way of a link, another letter, or drive A: and the folder that it is */
int OsSame(const char *a, const char *b) {
    const char *p[2] = {a, b}; WCHAR w[WP], n[2][WP]; BY_HANDLE_FILE_INFORMATION f[2]; int i, named = 1;
    for(i = 0; i < 2; i++) {
        HANDLE h = CreateFileW(W(p[i], w), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
        if(h == INVALID_HANDLE_VALUE) return 0;
        DWORD l = GetFinalPathNameByHandleW(h, n[i], WP, 0);
        if(!l || l >= WP) named = 0;
        if(!GetFileInformationByHandle(h, &f[i])) memset(&f[i], 0, sizeof(f[i]));
        CloseHandle(h);
    }
    if(named && !_wcsicmp(n[0], n[1])) return 1;
    /* two names of one file (a hard link). Its number alone is not enough: some network drives give every file the same */
    return f[0].dwVolumeSerialNumber == f[1].dwVolumeSerialNumber && f[0].nFileIndexLow == f[1].nFileIndexLow && f[0].nFileIndexHigh == f[1].nFileIndexHigh &&
        (f[0].nFileIndexLow || f[0].nFileIndexHigh) && (!named || (f[0].nNumberOfLinks > 1 && f[1].nNumberOfLinks > 1 && f[0].nFileSizeLow == f[1].nFileSizeLow));
}
int OsDriveThere(int letter) { return letter >= 'A' && letter <= 'Z' && (GetLogicalDrives() >> (letter - 'A') & 1); }
