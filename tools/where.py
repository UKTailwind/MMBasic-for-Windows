#!/usr/bin/env python3
"""Where a running MMBasic.exe is: where.py pid [samples]: each thread that is in the exe or a loadable program, its place and the calls on its stack,
as addresses (names.sh names those of the exe; an app's are in ~/mmb4w-build/sdk/*/map.txt)."""
import ctypes as C, sys, time, collections
k = C.windll.kernel32; H = C.c_void_p
k.OpenThread.restype = k.OpenProcess.restype = k.CreateToolhelp32Snapshot.restype = H
class TE(C.Structure): _fields_ = [("sz", C.c_ulong), ("u", C.c_ulong), ("tid", C.c_ulong), ("pid", C.c_ulong), ("b", C.c_long), ("d", C.c_long), ("f", C.c_ulong)]
def sample(pid, n=20, gap=.02):
    p = H(k.OpenProcess(0x10, 0, pid)); s = H(k.CreateToolhelp32Snapshot(4, 0)); e = TE(); e.sz = C.sizeof(e); t = []
    ok = k.Thread32First(s, C.byref(e))
    while ok:
        if e.pid == pid: t.append(e.tid)
        ok = k.Thread32Next(s, C.byref(e))
    out = collections.Counter()
    for _ in range(n):
        for tid in t:
            h = H(k.OpenThread(0x1FFFFF, 0, tid)); b = C.create_string_buffer(1232 + 16); a = (C.addressof(b) + 15) & ~15; C.c_ulong.from_address(a + 0x30).value = 0x100003
            k.SuspendThread(h); k.GetThreadContext(h, H(a)); rip = C.c_ulonglong.from_address(a + 0xF8).value; rsp = C.c_ulonglong.from_address(a + 0x98).value
            st = (C.c_ulonglong * 400)(); g = C.c_size_t(); k.ReadProcessMemory(p, H(rsp), st, 3200, C.byref(g)); k.ResumeThread(h); k.CloseHandle(h)
            f = [x for x in [rip] + list(st) if 0x10001000 <= x < 0x10240000 or 0x14001000 <= x < 0x1F000000][:12]
            if f: out[(tid, " ".join("%x" % x for x in f))] += 1
        time.sleep(gap)
    return out
if __name__ == "__main__":
    for (tid, f), c in sample(int(sys.argv[1]), int(sys.argv[2]) if len(sys.argv) > 2 else 20).most_common(12): print(c, tid, f)
