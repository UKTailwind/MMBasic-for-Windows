/* What FileIO.c's resolve_path takes from unistd.h and sys/stat.h (whose io.h has another setmode): there are no links */
#ifndef WIN_UNISTD_H
#define WIN_UNISTD_H
struct stat { unsigned st_mode; };
#define S_ISLNK(m) 0
#endif
