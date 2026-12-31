"""tie(popen): the program started ends when this script does, however the script ends."""
import os
EXENAME = "MMBasic.exe" if os.name == "nt" else "mmbasic"
if os.name == "nt":
    import ctypes, ctypes.wintypes as W
    k = ctypes.WinDLL("kernel32")
    class B(ctypes.Structure): _fields_ = [("a", ctypes.c_int64 * 2), ("flags", W.DWORD), ("b", ctypes.c_size_t * 2), ("n", W.DWORD), ("c", ctypes.c_size_t), ("d", W.DWORD * 2)]
    class X(ctypes.Structure): _fields_ = [("b", B), ("io", ctypes.c_uint64 * 6), ("m", ctypes.c_size_t * 4)]
    k.CreateJobObjectW.restype = W.HANDLE; k.AssignProcessToJobObject.argtypes = [W.HANDLE, W.HANDLE]; k.SetInformationJobObject.argtypes = [W.HANDLE, ctypes.c_int, ctypes.c_void_p, W.DWORD]
    JOB = k.CreateJobObjectW(None, None); x = X(); x.b.flags = 0x2000
    assert k.SetInformationJobObject(JOB, 9, ctypes.byref(x), ctypes.sizeof(x))
    def tie(p): k.AssignProcessToJobObject(JOB, int(p._handle)); return p
else:
    import atexit, signal, sys
    def end(p):
        if p.poll() is None: p.kill()
    signal.signal(signal.SIGTERM, lambda *a: sys.exit(1))
    def tie(p): atexit.register(end, p); return p
