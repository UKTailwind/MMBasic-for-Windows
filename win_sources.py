"""Which of core/'s files are compiled, for build.py."""
import glob, os
SKIP = set()
def core_files():
    fs = sorted(glob.glob("core/Src/*.c") + glob.glob("core/Src/*.cpp") + glob.glob("core/Src/Image/*.c") + glob.glob("core/Src/ymfm/*.cpp")
                + glob.glob("core/Middlewares/Third_Party/libnsgif/*.c") + glob.glob("core/FATFS/*.c")
                + glob.glob("core/Src/net/*.c") + glob.glob("core/Src/net/picomite/*.c") + glob.glob("core/Middlewares/Third_Party/mbedtls/library/*.c")
                # of lwIP: its buffers, heap, timers and altcp; win/lwip.c has its TCP, UDP and DNS
                + ["core/Middlewares/Third_Party/lwip/src/" + f for f in ("core/altcp.c", "core/altcp_alloc.c", "core/altcp_tcp.c", "core/def.c", "core/mem.c", "core/memp.c", "core/pbuf.c",
                   "core/stats.c", "core/timeouts.c", "core/inet_chksum.c", "core/ipv4/ip4_addr.c", "apps/altcp_tls/altcp_tls_mbedtls_mem.c")])
    return [f for f in fs if os.path.basename(f) not in SKIP]
LIBS = "-lws2_32 -lsetupapi -liphlpapi -lbcrypt -lole32 -luuid -lshell32 -lwinmm -lgdi32 -luser32 -ld2d1 -ldwmapi".split()
