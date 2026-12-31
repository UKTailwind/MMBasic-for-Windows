#ifndef _FILE_DEFINED
#define _FILE_DEFINED
struct _iobuf;
typedef struct _iobuf FILE;
#endif
#undef _WIN32
#define _WIN32 1
#undef __WIN32
#define __WIN32 1
#undef __WIN32__
#define __WIN32__ 1
#undef WIN32
#define WIN32 1
#undef _WIN64
#define _WIN64 1
#undef __WIN64
#define __WIN64 1
#undef __WIN64__
#define __WIN64__ 1
#undef WIN64
#define WIN64 1
#undef __MINGW32__
#define __MINGW32__ 1
#undef __MINGW64__
#define __MINGW64__ 1
#undef __MSVCRT__
#define __MSVCRT__ 1
#undef WINNT
#define WINNT 1
#undef __WINNT
#define __WINNT 1
#undef __WINNT__
#define __WINNT__ 1
#undef gettimeofday
#define gettimeofday win_gettimeofday
#undef _ltoa
#define _ltoa win__ltoa
#undef _ultoa
#define _ultoa win__ultoa
#undef _itoa
#define _itoa win__itoa
