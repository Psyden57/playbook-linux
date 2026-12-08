/* LD_PRELOAD ioctl logger for the pvr bridge command — the SAFE, focused
 * variant used to instrument the system compositor for one boot.
 *
 * Session 93.  The live /proc probe can name the bridge command a wedged thread
 * is in, but it reads the OUT buffer MID-FLIGHT, i.e. the previous call's
 * result.  This logger reads OUT AFTER ioctl() returns, so it reports the real
 * eError of that call — the datum needed to tell "the kick was refused (and
 * with what)" from "the kick succeeded".
 *
 * Differences from pvrbridgelog.c (the test-client logger):
 *   - writes to a FILE (default /tmp/pvrbridge.log), not stderr, so it cannot
 *     flood the compositor's log / the console;
 *   - logs only the commands that matter by default (SGX_DOKICK=90 and
 *     EVENT_OBJECT_WAIT=73) plus ANY non-zero eError, so a wedge cannot produce
 *     an unbounded stream;
 *   - RATE LIMITS (default 400 lines/s) and counts drops;
 *   - guards the OUT dereference: only reads when the ioctl returned 0 and
 *     hParamOut is a plausible user address, so a pre-dispatch rejection with a
 *     garbage pointer cannot fault the compositor.
 *
 * Env knobs (all optional):
 *   PVRL_LOG   output path            (default /tmp/pvrbridge.log)
 *   PVRL_IDS   comma ids to always log (default "90,73")
 *   PVRL_MAX   max lines per second   (default 400)
 *
 * Target ABI: 32-bit ARM.  PVRSRV_BRIDGE_PACKAGE, PVR_ABI_COMPAT >= 1.17:
 *     0 ui32BridgeID 4 ui32Size 8 hParamIn 12 hParamOut
 *    16 ui32InBufferSize 20 ui32OutBufferSize 24 hKernelServices
 *
 * Build (musl):  $MUSL_CC -shared -fPIC -O2 -o pvrbridgelog-file.so \
 *                    pvrbridgelog-file.c -ldl
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <dlfcn.h>
#include <sys/ioctl.h>

typedef int (*ioctl_fn)(int, int, ...);

#define BRIDGE_NR    0x40
#define PKG_SIZE     28

struct pkg {
    uint32_t bridge_id;
    uint32_t size;
    uint32_t hParamIn;
    uint32_t hParamOut;
    uint32_t in_size;
    uint32_t out_size;
    uint32_t hKernelServices;
};

static int   g_fd = -1;
static int   g_ids[8];
static int   g_nids;
static long  g_max = 400;
static int   g_inited;
static time_t g_sec;
static int   g_this_sec;
static unsigned long g_dropped;

static void init_once(void)
{
    const char *p;
    g_fd = -1;
    g_nids = 0;
    g_inited = 1;
    p = getenv("PVRL_LOG");
    if (!p || !*p)
        p = "/tmp/pvrbridge.log";
    g_fd = open(p, O_WRONLY | O_CREAT | O_APPEND, 0644);
    p = getenv("PVRL_MAX");
    if (p && *p)
        g_max = atol(p);
    p = getenv("PVRL_IDS");
    if (!p || !*p)
        p = "90,73";
    {
        char buf[64];
        char *tok, *save;
        strncpy(buf, p, sizeof(buf) - 1);
        buf[sizeof(buf) - 1] = 0;
        for (tok = strtok_r(buf, ",", &save); tok && g_nids < 8;
             tok = strtok_r(NULL, ",", &save))
            g_ids[g_nids++] = atoi(tok);
    }
}

static int rate_ok(void)
{
    time_t now = time(NULL);
    if (now != g_sec) {
        g_sec = now;
        g_this_sec = 0;
    }
    if (g_this_sec >= g_max) {
        g_dropped++;
        return 0;
    }
    g_this_sec++;
    return 1;
}

static int wanted(uint32_t idx, int enz)
{
    int i;
    /* The ids in PVRL_IDS are always logged (their OUT is a
     * PVRSRV_BRIDGE_RETURN, so the first word is eError).  For everything else
     * log only a non-zero first word — but only when the command's OUT really
     * begins with eError, or the "error" is just the first field of some other
     * struct.  These are the ones whose OUT is PVRSRV_BRIDGE_RETURN. */
    static const int err_ok[] = { 73, 74, 75, 80, 81, 82, 83, 90, 100, 107,
                                  108, 109, 110, 111, 112, 113, 114, 115 };
    if (enz) {
        for (i = 0; i < (int)(sizeof(err_ok) / sizeof(err_ok[0])); i++)
            if ((int)idx == err_ok[i])
                return 1;
    }
    for (i = 0; i < g_nids; i++)
        if ((int)idx == g_ids[i])
            return 1;
    return 0;
}

static int plausible_ptr(uint32_t a)
{
    return a >= 0x10000u && a < 0xfffe0000u;
}

static void emit(const char *fmt, ...)
{
    char line[256];
    va_list ap;
    int n;
    va_start(ap, fmt);
    n = vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    if (n > 0 && g_fd >= 0)
        (void)!write(g_fd, line, (size_t)(n < (int)sizeof(line) ? n : (int)sizeof(line) - 1));
}

int ioctl(int fd, int req, ...)
{
    static ioctl_fn real;
    va_list ap;
    void *arg;
    unsigned int r, nr, ty, sz;
    int is_bridge, ret;
    struct pkg before;

    if (!real)
        real = (ioctl_fn)dlsym(RTLD_NEXT, "ioctl");

    va_start(ap, req);
    arg = va_arg(ap, void *);
    va_end(ap);

    r = (unsigned int)req;
    nr = r & 0xff;
    ty = (r >> 8) & 0xff;
    sz = (r >> 16) & 0x3fff;
    is_bridge = (nr == BRIDGE_NR && ty == 0x64 && sz == PKG_SIZE);

    if (!is_bridge)
        return real(fd, req, arg);

    if (!g_inited)
        init_once();

    memset(&before, 0, sizeof(before));
    if (arg)
        before = *(struct pkg *)arg;

    ret = real(fd, req, arg);

    /* only deref the OUT buffer when this call completed and the pointer could
     * be a real user address — never on a pre-dispatch rejection */
    {
        uint32_t eError = 0xdeadbeef;
        int have = 0;
        if (ret == 0 && plausible_ptr(before.hParamOut)) {
            eError = *(volatile uint32_t *)(uintptr_t)before.hParamOut;
            have = 1;
        }
        if (wanted(before.bridge_id & 0xff, have && eError != 0) && rate_ok()) {
            if (have)
                emit("t=%ld pid=%d id=%u(0x%x) in=0x%x/%u out=0x%x/%u "
                     "ret=%d eError=%u(0x%x)\n",
                     (long)time(NULL), (int)getpid(),
                     before.bridge_id & 0xff, before.bridge_id,
                     before.hParamIn, before.in_size, before.hParamOut,
                     before.out_size, ret, eError, eError);
            else
                emit("t=%ld pid=%d id=%u(0x%x) in=0x%x/%u out=0x%x/%u "
                     "ret=%d eError=unread\n",
                     (long)time(NULL), (int)getpid(),
                     before.bridge_id & 0xff, before.bridge_id,
                     before.hParamIn, before.in_size, before.hParamOut,
                     before.out_size, ret);
        }
    }
    return ret;
}
