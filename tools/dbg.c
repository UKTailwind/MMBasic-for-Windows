/* A small debugger: runs a program and tells where each exception it does not handle itself is. dbg.exe program args */
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <stdio.h>
int main(void) {
    char *c = GetCommandLineA(); STARTUPINFOA si = {sizeof(si)}; PROCESS_INFORMATION pi; DEBUG_EVENT e; int all = 0;
    if(*c == '"') { c++; while(*c && *c != '"') c++; if(*c) c++; } else while(*c && *c != ' ') c++;
    while(*c == ' ') c++;
    if(!strncmp(c, "-all ", 5)) { all = 1; c += 5; }
    if(!CreateProcessA(NULL, c, NULL, NULL, FALSE, DEBUG_ONLY_THIS_PROCESS, NULL, NULL, &si, &pi)) { printf("cannot start: %lu\n", GetLastError()); return 1; }
    DWORD t0 = GetTickCount(); int n = 0;
    for(;;) {
        DWORD go = DBG_CONTINUE;
        if(!WaitForDebugEvent(&e, 1000)) { if(GetTickCount() - t0 > 30000) { TerminateProcess(pi.hProcess, 9); break; } continue; }
        if(e.dwDebugEventCode == EXIT_PROCESS_DEBUG_EVENT) { printf("exit %lx\n", e.u.ExitProcess.dwExitCode); break; }
        if(e.dwDebugEventCode == EXCEPTION_DEBUG_EVENT) {
            EXCEPTION_RECORD *r = &e.u.Exception.ExceptionRecord;
            if(r->ExceptionCode != EXCEPTION_BREAKPOINT) go = DBG_EXCEPTION_NOT_HANDLED;
            if(r->ExceptionCode != EXCEPTION_BREAKPOINT && (all || !e.u.Exception.dwFirstChance || n < 4)) {
                HANDLE h = OpenThread(THREAD_ALL_ACCESS, FALSE, e.dwThreadId); CONTEXT x; x.ContextFlags = CONTEXT_FULL;
                GetThreadContext(h, &x);
                printf("%s %08lx at %llx %s %llx thread %lu rsp %llx rbp %llx rax %llx rcx %llx rdx %llx rbx %llx rsi %llx rdi %llx\n calls:", e.u.Exception.dwFirstChance ? "first" : "LAST", r->ExceptionCode,
                    (unsigned long long)r->ExceptionAddress, r->NumberParameters ? (r->ExceptionInformation[0] ? "write" : "read") : "", (unsigned long long)(r->NumberParameters > 1 ? r->ExceptionInformation[1] : 0), e.dwThreadId, x.Rsp, x.Rbp, x.Rax, x.Rcx, x.Rdx, x.Rbx, x.Rsi, x.Rdi);
                unsigned long long s[1024]; SIZE_T g = 0; int k = 0;
                for(int j = 0; j < 1024 && k < 30; j++) if(ReadProcessMemory(pi.hProcess, (void *)(x.Rsp + j * 8), s, 8, &g) && s[0] > 0x10001000 && s[0] < 0x101d9000) { printf(" %llx", s[0]); k++; }
                printf("\n"); fflush(stdout); n++;
                CloseHandle(h);
                if(!e.u.Exception.dwFirstChance) { TerminateProcess(pi.hProcess, 8); }
            }
        }
        ContinueDebugEvent(e.dwProcessId, e.dwThreadId, go);
    }
    return 0;
}
