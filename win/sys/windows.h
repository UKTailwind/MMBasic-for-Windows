/* What ff.h takes from windows.h when it finds itself on Windows: the types, and nothing else. */
#ifndef WIN_WINDOWS_H
#define WIN_WINDOWS_H
#include <stdint.h>
typedef unsigned int UINT;
typedef unsigned char BYTE;
typedef uint16_t WORD, WCHAR;
typedef uint32_t DWORD;
typedef uint64_t QWORD;
#endif
